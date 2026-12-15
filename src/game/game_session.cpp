// The game session (0x0300201c): runs levels on a play screen.
// Hand-converted from the ROM (0x08004fb8..0x08005798).
#include "game/play_screen.hpp"
#include "game/world.hpp"

namespace game {

namespace {
// The bonus levels (resources 0x2d..0x31, the 20-second ones) show the HUD in
// its timed mode and start the clock at once.
bool IsBonusLevel(const LevelInfo& info) { return u8(info.resourceId - 0x2d) < 5; }

template <class Fn> void Notify(ObjectList& list, Fn fn) {
    list.ForEach([&](void* l) { fn(static_cast<PlayScreenListener*>(l)); });
}
}  // namespace

void GameSession::Create() { gSession = new GameSession; }

void GameSession::Destroy() {
    delete gSession;
    gSession = nullptr;
}

GameSession::GameSession() {}

GameSession::~GameSession() {}

void GameSession::StartLevel(u8 lv) { Begin(lv); }

void GameSession::StartDemo(u8 lv, u32 recording) {
    Begin(lv);
    screen->StartDemo(recording);
}

void GameSession::Begin(u8 lv) {
    const LevelInfo& info = kLevelInfo[lv];
    if (IsBonusLevel(info)) {
        Save()->set_field90(3);
        Save()->StartTimer();
    } else {
        Save()->set_field90(2);
    }
    OpenScreen(info, lv);
    screen->AddListener(this);
}

void GameSession::EndLevel(bool clearScore) {
    if (screen) ListRemove(&screen->listeners(), static_cast<PlayScreenListener*>(this));
    CloseScreen(clearScore);
}

void GameSession::OpenScreen(const LevelInfo& info, u8 lv) {
    level = lv;
    if (info.flag0 == 0) screen = NewLevelScreen();
    screen->Start(info.resourceId);
}

void GameSession::CloseScreen(bool clearScore) {
    screen->Stop(clearScore);
    delete screen;
    screen = nullptr;
}

void GameSession::OnLevelEvent() { Notify(listeners_, [](PlayScreenListener* l) { l->OnLevelEvent(); }); }
void GameSession::OnDemoEnded() { Notify(listeners_, [](PlayScreenListener* l) { l->OnDemoEnded(); }); }
void GameSession::OnGameOver() { Notify(listeners_, [](PlayScreenListener* l) { l->OnGameOver(); }); }

GameSession* gSession = nullptr;
}  // namespace game
