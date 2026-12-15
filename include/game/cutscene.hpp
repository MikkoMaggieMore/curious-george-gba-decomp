// Cutscene objects. Hand-converted from the ROM; see src/game/cutscene.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/side_scrolling_player.hpp"

namespace game {

// CutSceneEvent (0x0801e948..0x0801ed70, 0x3c bytes): on any message, gives
// the player one cutscene command, then waits for the player to report it
// finished (observer event 8) and fires its targets.
struct CutSceneEventDef : PlacedObjectDef {
    u32 command;          // +0x14 see CutSceneEvent::Command
    u32 arg;              // +0x18 for kCommand16A / kCommand16B
    TargetList onDone;    // +0x1c sent kMsgTrigger
    u8  once;             // +0x24 remove the object afterwards
};

class CutSceneEvent : public Entity, public PlayerObserver {
 public:
    enum Command : u32 {
        kStandHere = 0, kCommand16A = 1, kCommand16B = 2, kReleaseCamera = 3,
        kLockCameraHere = 4, kMoveCameraHere = 5, kLockCameraInPlace = 6,
        kEnterCutscene = 7, kExitCutscene = 8, kNothing9 = 9, kClearBodyFlag = 10,
        kSetBodyFlag = 11, kStopSong = 12, kCommand25 = 13, kLevelIntro = 14,
        kLevelEnd = 15, kGameEnd = 16, kFreeze = 17, kRocket = 18, kBubble = 19,
        kCommand31 = 20, kBalloonMinigame = 21, kNothing22 = 22,
    };

    GAME_PLACED_CLASS(CutSceneEvent)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801e968
    CutSceneEvent(u16 type, const PlacedObjectDef* def);                            // 0x0801e984
    ~CutSceneEvent() override;                                                      // 0x0801e9e0
    void Update() override {}                                                       // 0x0801ed58
    void HandleMessage(Entity*, u32) override { Run(); }                            // 0x0801ea44
    void OnEvent08() override;                                                      // 0x0801ecf8

 private:
    bool Run();  // 0x0801ea54: false for commands that do nothing

    const CutSceneEventDef* def_;  // +0x34
    bool observing_ = false;       // +0x38
};

}  // namespace game
