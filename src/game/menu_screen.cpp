// The menu screen (0x080113cc..0x08013398) and the game-mode list
// (0x0801339c..0x08013400). Hand-converted from the ROM.
#include "game/screen.hpp"
#include "game/display.hpp"
#include "game/play_screen.hpp"  // SystemEventHandler
#include "game/sound.hpp"
#include "gba/hardware.hpp"

namespace game {

// ------------------------------------------------------------------ page tables
// 0x0806b37c
const MenuPage kMenuPages[36] = {
    {59, 59, 1, 0}, {58, 59, 1, 0}, {60, 60, 1, 0}, {63, 63, 1, 0}, {56, 56, 1, 0},
    {57, 57, 1, 0}, {0, 0, 0, 0},   {1, 1, 0, 0},   {2, 2, 0, 0},   {3, 3, 0, 0},
    {4, 4, 0, 0},   {14, 14, 0, 0}, {15, 15, 0, 0}, {16, 16, 0, 0}, {17, 17, 0, 0},
    {18, 18, 0, 0}, {19, 19, 0, 0}, {20, 20, 0, 0}, {5, 5, 0, 0},   {22, 22, 0, 0},
    {8, 8, 0, 0},   {11, 11, 0, 0}, {12, 12, 0, 0}, {21, 21, 0, 0}, {23, 23, 0, 0},
    {24, 24, 0, 0}, {25, 25, 0, 0}, {26, 26, 0, 0}, {6, 6, 0, 0},   {7, 7, 0, 0},
    {9, 9, 0, 0},   {10, 10, 0, 0}, {27, 27, 0, 0}, {28, 28, 0, 0}, {29, 29, 0, 0},
    {30, 30, 0, 0},
};

namespace {
constexpr u32 X = 0xffff;
// 0x0806b49c and 0x0806b4fc
const u32 kMenuLinksA[24] = {0xf, 0x11, 0x17, X, X, 0x13, X, X, 0x18, X, 0x19, X,
                             0x1a, 0x1b, X, X, X, X, X, 0x20, 0x21, 0x22, 0x23, 0};
const u32 kMenuLinksB[24] = {X, 0x12, 6, X, 7, X, X, 8, X, 9, X, 0xa,
                             X, 0x15, 0x1d, X, 0x14, 0x1f, X, 0xb, 0xc, 0xd, 0xe, 0};

// The page history kept between two menu screens (IWRAM 0x0300001c; set up by
// the static constructor 0x0801308c).
ByteStack gSavedHistory;

// The frame's end, done by hand where a screen tears itself down or swaps a
// map outside the main loop.
void FlushFrame() {
    FlushKilledObjects();
    DrawSprites();
    RunTasks();
    gDisplay->RespawnRefresh();
    WaitForVBlank();
}
}  // namespace

bool HasMenuLinkA(s32 i) { return kMenuLinksA[i] != X; }  // 0x08012fe8
bool HasMenuLinkB(s32 i) { return kMenuLinksB[i] != X; }  // 0x08013004
u32 MenuLinkA(s32 i) { return kMenuLinksA[i]; }           // 0x08013020
u32 MenuLinkB(s32 i) { return kMenuLinksB[i]; }           // 0x08013030

u8 gMenuHistorySaved = 0;

// ------------------------------------------------------------------ game-mode list
// The list of GameMode objects (gGameModes): an ObjectList with a virtual
// destructor (0xc bytes; vtable 0x02000cf8, its vptr at +8).
namespace {
struct GameModeList : ObjectList {
    GameModeList() {}            // 0x0801339c
    virtual ~GameModeList() {}   // 0x080133bc
};
}  // namespace

ObjectList* gGameModes = nullptr;

void CreateGameModeList() { gGameModes = new GameModeList; }  // 0x080133e4

void DestroyGameModeList() {  // 0x08013400
    if (gGameModes) delete static_cast<GameModeList*>(gGameModes);
    gGameModes = nullptr;
}

// ------------------------------------------------------------------ MenuScreen
const MenuScreen::SM::State MenuScreen::kShutdownState = {
    &MenuScreen::ShutdownState_Enter, &MenuScreen::ShutdownState_Update,
    &MenuScreen::ShutdownState_Exit, "ShutdownState"};
const MenuScreen::SM::State MenuScreen::kLoadingScreenState = {
    &MenuScreen::LoadingScreenState_Enter, &MenuScreen::LoadingScreenState_Update,
    &MenuScreen::LoadingScreenState_Exit, "LoadingScreenState"};
const MenuScreen::SM::State MenuScreen::kRunningScreenState = {
    &MenuScreen::RunningScreenState_Enter, &MenuScreen::RunningScreenState_Update,
    &MenuScreen::RunningScreenState_Exit, "RunningScreenState"};
const MenuScreen::SM::State MenuScreen::kUnloadingScreenState = {
    &MenuScreen::UnloadingScreenState_Enter, &MenuScreen::UnloadingScreenState_Update,
    &MenuScreen::UnloadingScreenState_Exit, "UnloadingScreenState"};
const MenuScreen::SM::State MenuScreen::kWaitForEntityDeletionState = {
    &MenuScreen::WaitForEntityDeletionBeforeChangingToLoadingScreenState_Enter,
    &MenuScreen::WaitForEntityDeletionBeforeChangingToLoadingScreenState_Update,
    &MenuScreen::WaitForEntityDeletionBeforeChangingToLoadingScreenState_Exit,
    "WaitForEntityDeletionBeforeChangingToLoadingScreenState"};
const MenuScreen::SM::State MenuScreen::kFadeUpMapState = {
    &MenuScreen::FadeUpMapState_Enter, &MenuScreen::FadeUpMapState_Update,
    &MenuScreen::FadeUpMapState_Exit, "FadeUpMapState"};
const MenuScreen::SM::State MenuScreen::kChangeScreenState = {
    &MenuScreen::ChangeScreenState_Enter, &MenuScreen::ChangeScreenState_Update,
    &MenuScreen::ChangeScreenState_Exit, "ChangeScreenState"};
const MenuScreen::SM::State MenuScreen::kFadeDownMapState = {
    &MenuScreen::FadeDownMapState_Enter, &MenuScreen::FadeDownMapState_Update,
    &MenuScreen::FadeDownMapState_Exit, "FadeDownMapState"};

MenuScreen::MenuScreen(u8 page, u8 slot, bool fadeTiles, bool fadeMap, bool canGoBack,
                       bool keepHistory, s32 mapX, s32 mapY)
    : EngineListObject(0x80), canGoBack_(canGoBack), fadeMap_(fadeMap),
      fadeTiles_(fadeTiles), slot_(slot), mapX_(mapX), mapY_(mapY) {
    SetPriority(0);
    // Coming back to the menu: carry on from the pages visited before, less
    // the one that was left (`page` is pushed in its place).
    if (gMenuHistorySaved && !keepHistory) RestoreHistory();
    Setup(page);
}

MenuScreen::~MenuScreen() {}

void MenuScreen::Setup(u8 page) {
    if (fadeTiles_) SetUpBlend();
    if (!gPersistentObjects) {
        ownsPersistent_ = 1;
        PersistentObjects::Create();
    }
    if (!gLevel) {
        ownsLevel_ = 1;
        Level::Create();
        gLevel->Begin(SideScrollingClassTable(), 5, 5);
        gLevel->setViewLayer(0);
    }
    CreateGameModeList();
    ListAdd(gGameModes, static_cast<GameMode*>(this));
    history_.Push(&page);
    sm_.Start(this, kFadeUpMapState);
}

// Tear everything down and tell the handlers how the menu ended.
void MenuScreen::Close() {
    if (ownsPersistent_) gPersistentObjects->KillAll();
    if (ownsLevel_) {
        gLevel->End();
        FlushFrame();
        Level::Destroy();
    }
    if (ownsPersistent_) PersistentObjects::Destroy();
    if (gGameModes) ListRemove(gGameModes, static_cast<GameMode*>(this));
    DestroyGameModeList();
    gKeypad->SetMode(Keypad::kLive);
    gDisplay->UnloadMap();
    Kill();
    const u8 result = result_;
    handlers_.ForEach([result](void* h) {
        static_cast<SystemEventHandler*>(h)->OnSystemEvent(result);
    });
}

void MenuScreen::Update() {
    gLevel->StreamObjects();
    TickSoundCooldowns();
    if (history_.Size() >= 2 &&
        ((Held(gba::KEY_B) && canGoBack_) || backRequested_))
        Back();
    sm_.Update(this);
}

bool MenuScreen::Held(u16 keys) const {
    return running_ && AnyKey(gKeypad->local.held, keys);
}

// Start a level: the history is kept for the way back only when the save data
// asks for it.
void MenuScreen::StartLevel() {
    if (Save()->flagAB()) {
        SaveHistory();
        gMenuHistorySaved = 1;
    }
    closing_ = 1;
    result_ = 0;
}

void MenuScreen::Command24() {
    SaveHistory();
    gMenuHistorySaved = 1;
    closing_ = 1;
    result_ = 2;
}

void MenuScreen::ScrollLayer(u8 layer, Fixed vx, Fixed vy) {
    if (!fadeMap_) return;
    // 0x08012f6c / 0x08012f98
    if (BackgroundLayer* bg = gDisplay->map.layers[layer]) {
        bg->EnableAutoScrollX();
        bg->SetAutoScrollSpeedX(vx);
    }
    if (BackgroundLayer* bg = gDisplay->map.layers[layer]) {
        bg->EnableAutoScrollY();
        bg->SetAutoScrollSpeedY(vy);
    }
}

// Back out of a page, or out of the menu from its first page.
void MenuScreen::Command20() {
    if (history_.Size() < 2) {
        closing_ = 1;
        result_ = 3;
    } else {
        backRequested_ = 1;
    }
}

void MenuScreen::Back() {
    PlayMenuSound(3);
    history_.Pop();
    pageChanged_ = 1;
    backRequested_ = 0;
}

void MenuScreen::SetUpBlend() {
    SetBlendMode(1);
    for (u8 layer = 0; layer < 4; ++layer) SetBlendLayer(layer, 2);
    SetBlendSprites(1);
    SetBlendAlpha(9, 9);
}

void MenuScreen::GoTo(u8 page) {
    u8 top;
    history_.Top(&top);
    if (history_.Empty() || page != top) {
        history_.Push(&page);
        pageChanged_ = 1;
    }
}

void MenuScreen::SaveHistory() const { gSavedHistory = history_; }

u8 MenuScreen::RestoreHistory() {
    history_ = gSavedHistory;
    u8 top;
    history_.Top(&top);
    history_.Pop();
    return top;
}

// ---- Shutdown: fade out (if anything is shown), then close.
void MenuScreen::ShutdownState_Enter() {
    if (fadeMap_ || fadeOnExit_) gScreenFader->FadeToColour(30, 0);
    gKeypad->SetMode(0);
}

void MenuScreen::ShutdownState_Update() {
    if (!fadeMap_ && !fadeOnExit_) {
        Close();
    } else if (gScreenFader->ColourFadeDone()) {
        SetUpBlend();
        Close();
    }
}

void MenuScreen::ShutdownState_Exit() { gKeypad->SetMode(Keypad::kLive); }

// ---- LoadingScreen: make the page's objects and blend them in.
void MenuScreen::LoadingScreenState_Enter() {
    gLevel->LoadGroup(kMenuPages[CurrentPage()].level, 0xffff, slot_, false);
    gLevel->SpawnGroup(slot_);
    gKeypad->SetMode(0);
    if (fadeTiles_) {
        blend_ = 15;
        BlendStep(blend_);
        blendTimer_ = 1;
    } else {
        SetBlendAlpha(0, 15);
    }
}

void MenuScreen::LoadingScreenState_Update() {
    if (fadeTiles_) {
        if (--blendTimer_ != 0) return;
        blendTimer_ = 1;
        BlendStep(--blend_);
        if (blend_ != 0) return;
    }
    sm_.Change(this, kRunningScreenState);
}

void MenuScreen::LoadingScreenState_Exit() {
    pageChanged_ = 0;
    gKeypad->SetMode(Keypad::kLive);
}

// ---- Running: wait for a command to close or change the page.
void MenuScreen::RunningScreenState_Update() {
    if (closing_ || pageChanged_) sm_.Change(this, kUnloadingScreenState);
}

// ---- Unloading: blend the page out, then go where the command said.
void MenuScreen::UnloadingScreenState_Enter() {
    if (fadeTiles_) {
        blend_ = 0;
        SetBlendAlpha(0, 15);
        blendTimer_ = 1;
    }
    gKeypad->SetMode(0);
}

void MenuScreen::UnloadingScreenState_Update() {
    if (fadeTiles_) {
        if (--blendTimer_ != 0) return;
        blendTimer_ = 1;
        BlendStep(blend_);
        if (++blend_ != 15) return;
    }
    if (closing_) {
        sm_.Change(this, kShutdownState);
        return;
    }
    const bool newMap = fadeMap_ && kMenuPages[CurrentPage()].map != map_;
    if (!newMap)
        sm_.Change(this, kWaitForEntityDeletionState);
    else if (!fadeMap_) {
        // Not reachable: newMap needs fadeMap.
        if (fadeOnExit_) sm_.Change(this, kChangeScreenState);
    } else {
        sm_.Change(this, kFadeDownMapState);
    }
}

void MenuScreen::UnloadingScreenState_Exit() {
    gLevel->DetachGroup(slot_);
    gKeypad->SetMode(Keypad::kLive);
}

// ---- WaitForEntityDeletion: one frame for the old page's objects to go.
void MenuScreen::WaitForEntityDeletionBeforeChangingToLoadingScreenState_Update() {
    sm_.Change(this, kLoadingScreenState);
}

// ---- FadeUpMap: show the page's map and fade the screen in.
void MenuScreen::FadeUpMapState_Enter() {
    const u16 map = kMenuPages[CurrentPage()].map;
    gDisplay->LoadMap(1, map, mapX_, mapY_, true);
    FlushFrame();
    map_ = map;
    PlayLevelMusic(u8(map));
    gKeypad->SetMode(0);
    // Without any fade the page goes up with the map.
    if (!fadeTiles_ && !fadeMap_) LoadingScreenState_Enter();
    gScreenFader->FadeToNormal(30);
}

void MenuScreen::FadeUpMapState_Update() {
    if (!gScreenFader->NormalFadeDone()) return;
    if (!fadeTiles_ && !fadeMap_)
        sm_.Change(this, kRunningScreenState);
    else
        sm_.Change(this, kLoadingScreenState);
}

void MenuScreen::FadeUpMapState_Exit() { gKeypad->SetMode(Keypad::kLive); }

// ---- ChangeScreen (never entered; see UnloadingScreenState_Update).
void MenuScreen::ChangeScreenState_Enter() { map_ = kMenuPages[CurrentPage()].map; }
void MenuScreen::ChangeScreenState_Update() { sm_.Change(this, kLoadingScreenState); }
void MenuScreen::ChangeScreenState_Exit() { gKeypad->SetMode(Keypad::kLive); }

// ---- FadeDownMap: fade the screen out, drop the map, and show the next one.
void MenuScreen::FadeDownMapState_Enter() {
    gScreenFader->FadeToColour(30, 0);
    gKeypad->SetMode(0);
}

void MenuScreen::FadeDownMapState_Update() {
    if (!gScreenFader->ColourFadeDone()) return;
    if (!closing_)
        sm_.Change(this, kFadeUpMapState);
    else
        sm_.Change(this, kShutdownState);
}

void MenuScreen::FadeDownMapState_Exit() {
    gDisplay->UnloadMap();
    gKeypad->SetMode(Keypad::kLive);
    FlushFrame();
}

}  // namespace game
