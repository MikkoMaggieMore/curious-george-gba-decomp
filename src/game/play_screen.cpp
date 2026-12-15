// The play screen's base class (0x03002014): starts and stops a level,
// pauses it, shows screens on top of it, and plays demos.
// Hand-converted from the ROM (0x080033cc..0x08004884, 0x08004fa4..0x08004fb4).
#include "game/play_screen.hpp"
#include "game/screen.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"
#include "game/world_map.hpp"  // gEffects
#include "gba/hardware.hpp"

namespace game {

PlayScreen* gPlayScreen;
u8 gInSubScreen;
u8 gScreenPaused;
u8 gRespawnPending;

namespace {
constexpr u32 kFrameIrq = 2;

// Pause menu events (sent to the screen's SystemEventHandler by the menu that
// the frame handler opens; meanings inferred from what the screen does).
enum : u32 {
    kEventContinue = 3,
    kEventExitLevel = 4,
    kEventQuit = 6,
    kEventRestart = 7,
};

// The music player's fade-out, if one is running, cut short.
void CancelMusicFade() {
    if (MusicFadeRunning()) {  // 0x08065416
        CancelMusicFadeNow();  // 0x080653ec
        gMusicPlayer->playing = 0;
        gMusicPlayer->fading = 0;
    }
}

template <class Fn> void Notify(ObjectList& list, Fn fn) {
    list.ForEach([&](void* l) { fn(static_cast<PlayScreenListener*>(l)); });
}

// Run frames (tasks, camera, display) until the fader is done.
template <class Done> void RunFramesUntil(Done done) {
    while (!done()) {
        RunTasks();
        gCamera->Update();
        RefreshDisplay();
        WaitForVBlank();
    }
}
}  // namespace

// SideScrollingClassTable() is in class_table.cpp.

bool LevelTransitionActive() { return false; }  // 0x080045c0

PlayScreen::PlayScreen() { gPlayScreen = this; }

PlayScreen::~PlayScreen() { gPlayScreen = nullptr; }

void PlayScreen::Start(u32 level) {
    OnStart();
    over_ = 0;
    level_ = level;
    if (HasLevel() && ShouldSpawnGroup(1, u8(level_))) gLevel->SpawnGroup(1);
    AddInterruptHandler(&PlayScreen::OnFrame, kFrameIrq, 0);
    gPlayerInterface->AddObserver(this);
    Save()->ResetLevelProgress();
    Save()->StartTimer();
    Save()->set_clockRunning(true);
    PlayLevelMusic(u8(level));
}

void PlayScreen::Stop(bool clearScore) {
    if (banner_) {
        banner_->Release();
        banner_ = nullptr;
    }
    if (gPlayerInterface) gPlayerInterface->RemoveObserver(this);
    gKeypad->SetMode(Keypad::kLive);
    RemoveInterruptHandler(&PlayScreen::OnFrame);
    level_ = 0;
    Save()->set_clockRunning(false);
    if (clearScore) Save()->set_score(0);
}

void PlayScreen::Update() {
    if (!gScreenPaused) UpdateAmbientSounds();
    // When the demo's recording runs out the keypad goes back to live input.
    if (demo_ && gKeypad->mode == Keypad::kLive)
        Notify(listeners_, [](PlayScreenListener* l) { l->OnDemoEnded(); });
}

// The frame handler: stream the level's objects, update the screen, and open
// the pause menu on Start.
void PlayScreen::OnFrame() {
    if (gInSubScreen || gScreenPaused) return;
    gLevel->StreamObjects();
    gPlayScreen->Update();
    if (gScreenFader->NormalFadeDone() && !gScreenPaused && AnyKey(gKeypad->local.pressed, gba::KEY_START)) {
        gPlayScreen->EnterSubScreen();
        MenuScreen* menu = new (PoolAlloc(SizedFor<MenuScreen, 0x90>())) MenuScreen(5, 1, true, true, true, true, 0, 0);
        ListAdd(&menu->handlers(), static_cast<SystemEventHandler*>(gPlayScreen));
    }
    if (gRespawnPending) gPlayScreen->RespawnPlayer();
}

void PlayScreen::Pause() {
    OnPause();
    gGamePaused = 1;
    gScreenPaused = 1;
    savedScroll_ = gDisplay->ScrollStep();
    gDisplay->ScrollBy({0, 0});
    if (HasLevel()) gLevel->DetachGroup(1);
    savedSong_ = gMusicPlayer->song;
    musicWasPlaying_ = gMusicPlayer->playing;
    CancelMusicFade();
    PauseSound();
    RemoveInterruptHandler(&PlayScreen::OnFrame);
    Save()->set_clockRunning(false);
    HideAllSprites();
    gEffects->Clear();
}

void PlayScreen::Resume() {
    gScreenPaused = 0;
    gGamePaused = 0;
    gKeypad->ignored = 0x3ff;  // every key must be let go first
    gKeypad->Poll();
    OnResume();
    if (HasLevel() && ShouldSpawnGroup(1, u8(level_))) gLevel->SpawnGroup(1);
    if (!musicWasPlaying_) {
        CancelMusicFade();
    } else if (gMusicPlayer->enabled &&
               (!gMusicPlayer->IsPlaying() || gMusicPlayer->CurrentSong() != savedSong_)) {
        if (gMusicPlayer->IsPlaying()) gMusicPlayer->Stop();
        gMusicPlayer->playing = 1;
        gMusicPlayer->song = savedSong_;
        StartSong(savedSong_);
    }
    ResumeSound();
    gDisplay->ScrollBy(savedScroll_);
    ApplyMusicVolume(MusicVolumeSetting());
    AddInterruptHandler(&PlayScreen::OnFrame, kFrameIrq, 0);
    Save()->set_clockRunning(true);
    ShowAllSprites();
}

void PlayScreen::OnSystemEvent(u32 event) {
    switch (event) {
    case kEventContinue:
        if (gInSubScreen) LeaveSubScreen();
        else Resume();
        return;
    case kEventExitLevel:
        ResumeSound();
        CancelMusicFade();
        Notify(listeners_, [](PlayScreenListener* l) { l->OnDemoEnded(); });
        break;
    case kEventQuit:
        Notify(listeners_, [](PlayScreenListener* l) { l->OnGameOver(); });
        over_ = 1;
        break;
    case kEventRestart:
        KeepStartValue15();
        Notify(listeners_, [](PlayScreenListener* l) { l->OnLevelEvent(); });
        break;
    default:
        break;
    }
    // Every choice but Continue leaves the menu here, without LeaveSubScreen:
    // the next level must not start "in a sub-screen", or OnFrame never runs.
    ApplyMusicVolume(MusicVolumeSetting());
    gScreenPaused = 0;
    gInSubScreen = 0;
}

void PlayScreen::OnEvent12() { gRespawnPending = 1; }

void PlayScreen::OnEvent05() {
    Notify(listeners_, [](PlayScreenListener* l) { l->OnGameOver(); });
    over_ = 1;
}

void PlayScreen::OnEvent07() {
    Save()->ClearCheckpoint();
    Notify(listeners_, [](PlayScreenListener* l) { l->OnLevelEvent(); });
}

void PlayScreen::StartDemo(u32 recording) {
    demo_ = 1;
    gKeypad->recording = GetResource(recording);
    gKeypad->SetMode(Keypad::kPlayback);
    banner_ = Sprite::Create(0x14, 120 << 8, 150 << 8);
    banner_->oam()->layer = 0;
    banner_->oam()->priority = 0;
}

void PlayScreen::EnterSubScreen() {
    Pause();
    OnEnterSubScreen();
    if (gLevel->begun() && gLevel->GroupLoaded(0)) gLevel->SetGroupSpawned(0, false);
    gScreenFader->FadeToColour(30, 0);
    RunFramesUntil([] { return gScreenFader->ColourFadeDone(); });
    PauseAllObjects();
    EmptyStub080009b4();
    savedCamera_ = {gCamera->x, gCamera->y};
    Unload();
    gInSubScreen = 1;
}

void PlayScreen::LeaveSubScreen() {
    gInSubScreen = 0;
    Reload(level_, savedCamera_.x >> 8, savedCamera_.y >> 8);
    gCamera->SnapTo(savedCamera_);
    OnStart();
    ResumeAllObjects();
    gScreenFader->FadeToNormal(30);
    RunFramesUntil([] { return gScreenFader->NormalFadeDone(); });
    if (gLevel->begun() && gLevel->GroupLoaded(0)) gLevel->SetGroupSpawned(0, true);
    Resume();
    OnLeaveSubScreen();
}

void PlayScreen::Reload(u32 level, s32 x, s32 y) { gDisplay->LoadMap(1, level, x, y, true); }

void PlayScreen::Unload() { gDisplay->UnloadMap(); }

void PlayScreen::RespawnPlayer() {
    const u32 level = level_;
    const Entity::Position p = gPlayerInterface->RespawnPosition();
    Stop(false);
    WaitForVBlank();
    Restart(level, p.x, p.y);
    gRespawnPending = 0;
}

u8 gGamePaused;  // 0x030020c8
}  // namespace game
