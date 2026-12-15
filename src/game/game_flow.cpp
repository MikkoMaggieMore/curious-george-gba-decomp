// The game's top-level flow (0x0801b5d8..0x0801e470). Hand-converted from
// the ROM.
#include "game/game_flow.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "game/world_map.hpp"

namespace game {

GameFlow* gGameFlow = nullptr;

namespace {
// The demos played from the title screen in turn (0x0806be80): the level and
// its recorded input.
struct Demo {
    u8 level;
    u32 recording;
};
const Demo kDemos[3] = {{1, 12}, {22, 13}, {5, 14}};

// The per-frame interrupt handler (0x0801e364).
void StepGameFlow() { gGameFlow->Step(); }
}  // namespace

#define GAME_FLOW_STATE(name)                                                      \
    const GameFlow::SM::State GameFlow::k##name = {&GameFlow::name##_Enter,        \
                                                   &GameFlow::name##_Update,       \
                                                   &GameFlow::name##_Exit, #name}
GAME_FLOW_STATE(TitleScreenState);
GAME_FLOW_STATE(CreditsScreenState);
GAME_FLOW_STATE(MainMenuState);
GAME_FLOW_STATE(NewGameState);
GAME_FLOW_STATE(MapScreenState);
GAME_FLOW_STATE(MapScreenPauseState);
GAME_FLOW_STATE(ContinueGameState);
GAME_FLOW_STATE(PreLevelCutsceneState);
GAME_FLOW_STATE(PostLevelCutsceneState);
GAME_FLOW_STATE(LevelState);
GAME_FLOW_STATE(DemoState);
#undef GAME_FLOW_STATE

void GameFlow::Create() { gGameFlow = new GameFlow; }

void GameFlow::Destroy() {
    delete gGameFlow;
    gGameFlow = nullptr;
}

GameFlow::GameFlow() : level_(GameSession::Unused08005140()) {}

void GameFlow::Start() {
    AddInterruptHandler(&StepGameFlow, 6, 0);
    GameSession::Create();
    gSession->AddListener(this);
    ResetGame();
    mapX_ = mapY_ = 0;
    sm_.Start(this, kTitleScreenState);
    KeepStartValue15();
}

void GameFlow::Stop() {
    RemoveInterruptHandler(&StepGameFlow);
    if (gSession) gSession->RemoveListener(this);
    GameSession::Destroy();
}

void GameFlow::Step() {
    Save()->TickClock();
    sm_.Update(this);
}

// A fresh game from the first level.
void GameFlow::ResetGame() {
    Save()->NewGame();
    Save()->SetCurrentLevel(GameSession::Unused08005140());
    level_ = GameSession::Unused08005140();
    mapX_ = mapY_ = 0;
}

void GameFlow::OpenMenu(u8 page, bool fadeTiles, bool fadeMap, s32 x, s32 y) {
    MenuScreen* menu = new (PoolAlloc(SizedFor<MenuScreen, 0x90>()))
        MenuScreen(page, 0, fadeTiles, fadeMap, false, true, x, y);
    ListAdd(menu ? &menu->handlers() : nullptr, static_cast<SystemEventHandler*>(this));
    result_ = kNone;
}

// ---------------------------------------------------------------- interfaces
void GameFlow::OnReset() {
    ResetGame();
    result_ = 1;
}

// Start: the main menu; timed out: a demo (the ROM also maps a 2 to 3).
void GameFlow::OnTitleDone(bool startPressed) { result_ = startPressed ? 1 : 2; }

// The menu screen's results: 0 start a level, 1 (Command8), 2 (Command24),
// 3 back out, 4 Start pressed, 5 (Command18).
void GameFlow::OnSystemEvent(u32 menuResult) {
    static const u8 kResults[6] = {1, 5, 6, 2, 3, 4};
    result_ = menuResult < 6 ? kResults[menuResult] : 1;
}

void GameFlow::OnScreenDone() { result_ = Save()->flagAD() ? 2 : 1; }

// ---------------------------------------------------------------- TitleScreen
void GameFlow::TitleScreenState_Enter() {
    TitleScreen* title = new (PoolAlloc(SizedFor<TitleScreen, 0xc4>())) TitleScreen(skipIntro_);
    ListAdd(title ? &title->listeners() : nullptr, static_cast<TitleScreenListener*>(this));
    skipIntro_ = 0;
    result_ = kNone;
}

void GameFlow::TitleScreenState_Update() {
    if (result_ == 1) sm_.Change(this, kMainMenuState);
    else if (result_ == 2) sm_.Change(this, kDemoState);
}

// ---------------------------------------------------------------- Demo
void GameFlow::DemoState_Enter() {
    Save()->set_skipSpeech(true);
    ResetGame();
    const Demo& demo = kDemos[demo_];
    if (++demo_ > 2) demo_ = 0;
    if (!gSession) GameSession::Create();
    gSession->StartDemo(demo.level, demo.recording);
    result_ = kNone;
}

// Any outcome ends the demo: back to the title, without its splashes.
void GameFlow::DemoState_Update() {
    if (result_ == kLevelDone || result_ == kGameOver || result_ == kToMap) {
        demoPlayed_ = 1;
        skipIntro_ = 1;
        sm_.Change(this, kTitleScreenState);
    }
}

void GameFlow::DemoState_Exit() {
    gSession->EndLevel(result_ == kGameOver);
    Save()->set_skipSpeech(false);
}

// ---------------------------------------------------------------- MainMenu
void GameFlow::MainMenuState_Enter() {
    OpenMenu(0, true, false);
    ResetGame();
}

void GameFlow::MainMenuState_Update() {
    if (result_ == 1) sm_.Change(this, kMapScreenState);
    else if (result_ == 4) sm_.Change(this, kNewGameState);
    else if (result_ == 6) sm_.Change(this, kCreditsScreenState);
}

void GameFlow::NewGameState_Update() { sm_.Change(this, kPreLevelCutsceneState); }

// ---------------------------------------------------------------- Credits
void GameFlow::CreditsScreenState_Enter() {
    CreditsScreen* credits = new (PoolAlloc(SizedFor<CreditsScreen, 0x64>())) CreditsScreen;
    SetBlendMode(0);
    ListAdd(credits ? &credits->listeners() : nullptr, static_cast<ScreenListener*>(this));
    result_ = kNone;
    Save()->clear_levelJustFinished();
}

void GameFlow::CreditsScreenState_Update() {
    if (result_ != kNone) sm_.Change(this, kMapScreenState);
}

// ---------------------------------------------------------------- MapScreen
void GameFlow::MapScreenState_Enter() {
    SetBlendMode(0);
    EffectPool::Create();
    OpenMenu(3, false, false, mapX_, mapY_);
    BackgroundLayer* map = gDisplay->map.layers[0];
    ResetLevelBounds();
    SetLevelBoundsIfUnset(0, 0, u16(map->MapWidthBlocks() << 5), u16(map->MapHeightBlocks() << 5));
    Save()->set_score(0);
    Save()->set_bonus(0);
    unknown_7c_ = 0;
    // Sprite 0x69 at (164, 162).
    EffectDesc desc = {};
    desc.resource = 0x69;
    desc.priority = 1;
    desc.x = ToFixed(164);
    desc.y = ToFixed(162);
    desc.drag = 0x100;
    desc.flag20 = 1;
    gEffects->Spawn(desc);
}

void GameFlow::MapScreenState_Update() {
    // Remember where the walker is, to open the map there next time.
    if (gMapCursor) {
        Entity::Position p;
        gMapCursor->GetPosition(&p);
        mapX_ = (p.x >> 8) - 120;
        mapY_ = (p.y >> 8) - 80;
    }
    if (result_ == 1) {
        level_ = Save()->currentLevel();
        sm_.Change(this, kPreLevelCutsceneState);
    } else if (result_ == 3) {
        sm_.Change(this, kMapScreenPauseState);
    }
}

void GameFlow::MapScreenState_Exit() {
    EffectPool::Destroy();
    Save()->set_flagAB(false);
    ResetLevelBounds();
}

void GameFlow::MapScreenPauseState_Enter() { OpenMenu(2, false, false); }

void GameFlow::MapScreenPauseState_Update() {
    if (result_ == 2) sm_.Change(this, kMapScreenState);
    else if (result_ == 3) sm_.Change(this, kTitleScreenState);
}

// ---------------------------------------------------------------- Continue
void GameFlow::ContinueGameState_Enter() { OpenMenu(4, false, false); }

void GameFlow::ContinueGameState_Update() {
    if (result_ == 2) {
        sm_.Change(this, kMapScreenState);
        Save()->set_lives(3);
    } else if (result_ == 3) {
        sm_.Change(this, kTitleScreenState);
    }
}

// ---------------------------------------------------------------- cutscenes
void GameFlow::PreLevelCutsceneState_Enter() {
    if (!HasMenuLinkA(level_)) {
        result_ = 2;  // none: straight into the level
        return;
    }
    SetBlendMode(0);
    OpenMenu(u8(MenuLinkA(level_)), false, true);
}

void GameFlow::PreLevelCutsceneState_Update() {
    if (result_ == 3) sm_.Change(this, kMapScreenState);
    else if (result_ != kNone) sm_.Change(this, kLevelState);
}

void GameFlow::PostLevelCutsceneState_Enter() {
    SaveData* save = Save();
    if (HasMenuLinkB(level_) && (save->field90() != 4 || level_ > 14)) {
        SetBlendMode(0);
        OpenMenu(u8(MenuLinkB(level_)), false, true);
    } else {
        result_ = 2;
    }
    // Record the level's result on the world map.
    const u8 mode = save->field90();
    const u8 current = save->currentLevel();
    if (mode == 2) {
        if (save->LevelState(current) < 2) {
            save->set_levelJustFinished();
            save->set_fieldCC(current);
            if (current == 13) save->RaiseLevelState(save->currentLevel(), 2);
        }
    } else if (mode == 4) {
        save->RaiseLevelState(current, 4);
    }
}

void GameFlow::PostLevelCutsceneState_Update() {
    if (result_ == kNone) return;
    if (result_ == 1) sm_.Change(this, kPreLevelCutsceneState);
    else if (result_ == 6) sm_.Change(this, kCreditsScreenState);
    else sm_.Change(this, kMapScreenState);
}

// ---------------------------------------------------------------- Level
void GameFlow::LevelState_Enter() {
    gSession->StartLevel(level_);
    result_ = kNone;
}

void GameFlow::LevelState_Update() {
    if (result_ == kLevelDone) {
        if (level_ < GameSession::LevelCount())
            sm_.Change(this, kPostLevelCutsceneState);
        else
            sm_.Change(this, kTitleScreenState);
    } else if (result_ == kGameOver) {
        const u8 lives = Save()->infiniteLives() ? 99 : Save()->lives();
        if (lives == 0)
            sm_.Change(this, kContinueGameState);
        else
            sm_.Change(this, kLevelState);  // try again
    } else if (result_ == kToMap) {
        sm_.Change(this, kMapScreenState);
    }
}

void GameFlow::LevelState_Exit() {
    gSession->EndLevel(result_ == kGameOver);
    DriverStopAllSounds();
}

}  // namespace game
