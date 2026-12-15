// The game's top-level flow (0x0801b5d8..0x0801e470): title screen, demo,
// main menu, world map, cutscenes, levels and credits. Hand-converted in
// src/game/game_flow.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/play_screen.hpp"  // SystemEventHandler
#include "game/screen.hpp"
#include "game/world.hpp"

namespace game {

// The two interfaces at +0x08 and +0x28 whose callers are not in the
// converted code: one starts a fresh game at the main menu, the other only
// asks for the main menu (inferred from what their handlers do).
class GameResetListener {
 public:
    virtual void OnReset() = 0;  // slot 0
};
class GameMenuListener {
 public:
    virtual void OnMenu() = 0;  // slot 0
};

// 0x84 bytes at 0x030020c0 (vtables 0x02001520..0x02001570). It is not an
// engine object: an interrupt handler steps it once a frame. Each screen it
// opens reports back through one of its interfaces, which only records a
// result_; the state's update then acts on it.
class GameFlow : public PlayScreenListener,     // +0x00 (vptr +0x04) the session
                 public GameResetListener,      // +0x08 (vptr +0x0c)
                 public TitleScreenListener,    // +0x10 (vptr +0x14)
                 public SystemEventHandler,     // +0x18 (vptr +0x1c) the menus
                 public ScreenListener,         // +0x20 (vptr +0x24) the credits
                 public GameMenuListener {      // +0x28 (vptr +0x2c)
 public:
    static void Create();   // 0x0801e320
    static void Destroy();  // 0x0801e33c
    GameFlow();             // 0x0801b5d8
    virtual ~GameFlow() {}  // slot 3 0x0801b64c
    virtual const char* GetStateName() const { return sm_.name(); }  // slot 4 0x0801e470

    void Start();           // 0x0801b694
    void Stop();            // 0x0801b70c
    void Step();            // 0x0801e378

    // PlayScreenListener, through the session.
    void OnLevelEvent() override { result_ = kLevelDone; }  // 0x0801e104
    void OnDemoEnded() override { result_ = kToMap; }       // 0x0801e114
    void OnGameOver() override { result_ = kGameOver; }     // 0x0801e10c
    void OnReset() override;                                // 0x0801ba7c
    void OnTitleDone(bool startPressed) override;           // 0x0801bef0
    void OnSystemEvent(u32 menuResult) override;            // 0x0801d6d4
    void OnScreenDone() override;                           // 0x0801bf1c
    void OnMenu() override { result_ = 1; }                 // 0x0801bee8

    u8 level() const { return level_; }
    void set_level(u8 l) { level_ = l; }

 private:
    // What the current screen reported (result_). The menus' results are
    // mapped to 1-6 by OnSystemEvent.
    static constexpr u32 kNone = 0, kGameOver = 1, kToMap = 2, kLevelDone = 3;

    void ResetGame();  // 0x0801e400
    void OpenMenu(u8 page, bool fadeTiles, bool fadeMap, s32 x = 0, s32 y = 0);

    void TitleScreenState_Enter();          // 0x0801ba90
    void TitleScreenState_Update();         // 0x0801bac4
    void TitleScreenState_Exit() {}         // 0x0801bd4c
    void CreditsScreenState_Enter();        // 0x0801bd50
    void CreditsScreenState_Update();       // 0x0801bda0
    void CreditsScreenState_Exit() {}       // 0x0801bee4
    void MainMenuState_Enter();             // 0x0801bf54
    void MainMenuState_Update();            // 0x0801bfa4
    void MainMenuState_Exit() { KeepStartValue15(); }  // 0x0801c360
    void NewGameState_Enter() { level_ = 0; }          // 0x0801c36c
    void NewGameState_Update();             // 0x0801c380
    void NewGameState_Exit() {}             // 0x0801c4bc
    void MapScreenState_Enter();            // 0x0801c4c0
    void MapScreenState_Update();           // 0x0801c5d4
    void MapScreenState_Exit();             // 0x0801c8a8
    void MapScreenPauseState_Enter();       // 0x0801c8d8
    void MapScreenPauseState_Update();      // 0x0801c924
    void MapScreenPauseState_Exit() {}      // 0x0801cba4
    void ContinueGameState_Enter();         // 0x0801cba8
    void ContinueGameState_Update();        // 0x0801cbf4
    void ContinueGameState_Exit() {}        // 0x0801ce94
    void PreLevelCutsceneState_Enter();     // 0x0801ce98
    void PreLevelCutsceneState_Update();    // 0x0801cf0c
    void PreLevelCutsceneState_Exit() {}    // 0x0801d18c
    void PostLevelCutsceneState_Enter();    // 0x0801d190
    void PostLevelCutsceneState_Update();   // 0x0801d310
    void PostLevelCutsceneState_Exit() {}   // 0x0801d6d0
    void LevelState_Enter();                // 0x0801da58
    void LevelState_Update();               // 0x0801da78
    void LevelState_Exit();                 // 0x0801e0e0
    void DemoState_Enter();                 // 0x0801e11c
    void DemoState_Update();                // 0x0801e184
    void DemoState_Exit();                  // 0x0801e2dc

    using SM = StateMachine<GameFlow>;
    static const SM::State kTitleScreenState, kCreditsScreenState, kMainMenuState,
        kNewGameState, kMapScreenState, kMapScreenPauseState, kContinueGameState,
        kPreLevelCutsceneState, kPostLevelCutsceneState, kLevelState, kDemoState;

    s32 mapX_ = 0, mapY_ = 0;   // +0x30 where the world map was left (pixels)
    SM sm_;                     // +0x38
    u32 result_ = 0;            // +0x6c
    u8 level_;                  // +0x70 the level to play
    u32 demo_ = 0;              // +0x74 next of the three demos
    u8 demoPlayed_ = 0;         // +0x78
    u32 unknown_7c_ = 0;        // +0x7c
    u8 skipIntro_ = 0;          // +0x80 back from a demo: the title skips its splashes
};
extern GameFlow* gGameFlow;  // 0x030020c0

}  // namespace game
