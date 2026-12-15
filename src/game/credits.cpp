// The credits screen and the credits page sequence (0x0800f4c4..0x08010898,
// 0x08010aa4). Hand-converted from the ROM.
#include "game/screen.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {
constexpr u32 kCreditsLevel = 0x37;

void NotifyAll(ObjectList& list) {
    list.ForEach([](void* l) { static_cast<ScreenListener*>(l)->OnScreenDone(); });
}

}  // namespace

// 0x0800fda8 (a static constructor): two IWRAM words, 0x100 and 0, that
// nothing else in this part of the ROM reads.
Fixed gUnknown03000014 = 0x100;
Fixed gUnknown03000018 = 0;

// ------------------------------------------------------------------ CreditsScreen
const CreditsScreen::SM::State CreditsScreen::kFadeUpBackgroundState = {
    &CreditsScreen::FadeUpBackgroundState_Enter, &CreditsScreen::FadeUpBackgroundState_Update,
    &CreditsScreen::FadeUpBackgroundState_Exit, "FadeUpBackgroundState"};
const CreditsScreen::SM::State CreditsScreen::kDisplayCreditsState = {
    &CreditsScreen::DisplayCreditsState_Enter, &CreditsScreen::DisplayCreditsState_Update,
    &CreditsScreen::DisplayCreditsState_Exit, "DisplayCreditsState"};
const CreditsScreen::SM::State CreditsScreen::kWaitForExitState = {
    &CreditsScreen::WaitForExitState_Enter, &CreditsScreen::WaitForExitState_Update,
    &CreditsScreen::WaitForExitState_Exit, "WaitForExitState"};
const CreditsScreen::SM::State CreditsScreen::kCreditsCompletedState = {
    &CreditsScreen::CreditsCompletedState_Enter, &CreditsScreen::CreditsCompletedState_Update,
    &CreditsScreen::CreditsCompletedState_Exit, "CreditsCompletedState"};

CreditsScreen::CreditsScreen() : EngineListObject(0x80) {
    sm_.Start(this, kFadeUpBackgroundState);
    Level::Create();
    gLevel->Begin(SideScrollingClassTable(), 5, 5);
    gLevel->LoadGroup(kCreditsLevel, 0xffff, 0, true);  // streamed (0x0800f57c)
    gLevel->setViewLayer(0);
    gLevel->SpawnGroup(0);
    CreateGameModeList();
    ListAdd(gGameModes, static_cast<GameMode*>(this));
}

CreditsScreen::~CreditsScreen() {
    NotifyAll(listeners_);
    if (gGameModes) ListRemove(gGameModes, static_cast<GameMode*>(this));
    DestroyGameModeList();
    gLevel->End();
    WaitForVBlank();
    DrawSprites();
    RunTasks();
    gDisplay->RespawnRefresh();
    Level::Destroy();
}

void CreditsScreen::FadeUpBackgroundState_Enter() {
    gDisplay->LoadMap(1, kCreditsLevel, 0, 0, true);
    RunTasks();
    gDisplay->RespawnRefresh();
    WaitForVBlank();
    PlayLevelMusic(kCreditsLevel);
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
}

void CreditsScreen::FadeUpBackgroundState_Update() { sm_.Change(this, kDisplayCreditsState); }
void CreditsScreen::DisplayCreditsState_Update() { sm_.Change(this, kWaitForExitState); }

bool CreditsScreen::Pressed(u16 keys) const { return AnyKey(gKeypad->local.pressed, keys); }

void CreditsScreen::WaitForExitState_Update() {
    if (!Pressed(gba::KEY_START) && !AlwaysFalse() && !exit_) {
        gLevel->StreamObjects();
        return;
    }
    PlayMenuSound(2);
    sm_.Change(this, kCreditsCompletedState);
}

void CreditsScreen::CreditsCompletedState_Enter() { gScreenFader->FadeToColour(30, 0); }

void CreditsScreen::CreditsCompletedState_Update() {
    if (gScreenFader->ColourFadeDone()) {
        gDisplay->UnloadMap();
        Kill();
    }
}

// ------------------------------------------------------------------ CreditsSequence
CreditsSequence* gCreditsSequence;  // 0x0300206c

namespace {
struct CreditsPageEntry {
    u32 picture;
    u8 seconds;    // 0: until skipped
    u8 skippable;
    u8 pad[2];
};
// 0x0806b26c: one empty entry.
const CreditsPageEntry kCreditsPages[1] = {{0, 0, 0, {0, 0}}};
}  // namespace

void CreditsSequence::Create() { gCreditsSequence = new CreditsSequence; }

void CreditsSequence::Destroy() {
    delete gCreditsSequence;
    gCreditsSequence = nullptr;
}

CreditsSequence::CreditsSequence() = default;
CreditsSequence::~CreditsSequence() = default;

void CreditsSequence::ShowPage() {
    const CreditsPageEntry& e = kCreditsPages[page_];
    current_ = new (PoolAlloc(SizedFor<CreditsPage, 0x44>())) CreditsPage(e.picture, u16(e.seconds * 60), e.skippable);
    ListAdd(current_ ? &current_->pageListeners() : nullptr, this);
}

// Whatever happened, the listeners hear about it; a finished page is followed
// by the next one (with one page, there is none).
void CreditsSequence::OnPageDone(bool next) {
    ++page_;
    if (current_) ListRemove(&current_->pageListeners(), this);
    current_ = nullptr;
    if (next && page_ != 1) ShowPage();
    NotifyAll(listeners_);
}

// ------------------------------------------------------------------ CreditsPage
CreditsPage::CreditsPage(u32 picture, u16 frames, bool skippable)
    : frames_(frames), skippable_(skippable) {
    picture_ = new BackgroundPicture(1, picture, 0, 0);  // 0x08010aa4 (vtable 0x02000ba0)
    Open();
}

CreditsPage::~CreditsPage() {
    if (picture_) {
        delete picture_;
        picture_ = nullptr;
    }
}

void CreditsPage::Open() {
    WaitForVBlank();
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
    OnOpened();
}

void CreditsPage::Close() {
    WaitForVBlank();
    gScreenFader->FadeToColour(30, 0);
    gScreenFader->WaitForFade();
    OnClosed();
}

void CreditsPage::Tick() {
    if (frames_ != 0 && --frames_ == 0) Close();
}

void CreditsPage::OnKeyPressed(const u16* keys) {
    if (!skippable_) return;
    if (*keys & gba::KEY_START) Close();
    else if (*keys & (gba::KEY_A | gba::KEY_B)) Close();
}

void CreditsPage::OnClosed() {
    if (picture_) {
        delete picture_;
        picture_ = nullptr;
    }
    const bool next = !skipped_;
    pageListeners_.ForEach([next](void* l) { static_cast<CreditsPageListener*>(l)->OnPageDone(next); });
    Kill();
}

}  // namespace game
