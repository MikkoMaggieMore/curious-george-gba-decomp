// StructureEvent: front-end commands from level data. Hand-converted from the
// ROM; see src/game/structure_event.cpp.
#pragma once
#include "game/engine.hpp"

namespace game {

struct StructureEventDef : PlacedObjectDef {
    u32 arg;            // +0x14 command argument
    u32 command;        // +0x18 0-28
    TargetList onDone;  // +0x1c gets the triggering message when the command succeeds
    u16 arg2;           // +0x24 command 0's argument
};

// StructureEvent (0x08018af0..0x0801a4c8, 0x34 bytes; factory
// "UI_StructureEvent"). Starts paused (it has nothing to update) and enabled.
//   kMsgStart / kMsgStop  enable / disable
//   any other message     run the command; if it succeeds, pass the message on
// Commands (GameMode = the running game mode's command interface):
//    0 GameMode::Command0(arg2)          1 StartLevel at the current level
//    2 load a stored save (never: storage is stubbed)
//    3 write the save (stubbed), keeping the music right; fails
//    4 stop the music, load the save (stubbed; succeeds)
//    6 OpenPauseMenu   7 Command7   8 Command8   12 toggle option A8
//   18 Command18(arg)  19 flash the screen to colour arg and back (10 frames each)
//   20 Command20  21 Level::DetachGroup(1)  22 Command22  23 Command23
//   24 Command24  25 StartLevel at level arg  26 toggle option A7
//   27 toggle background layer arg (fails)   others: nothing (fails)
class StructureEvent : public Entity {
 public:
    GAME_PLACED_CLASS(StructureEvent)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08018b10
    StructureEvent(u16 type, const PlacedObjectDef* def);                            // 0x08018b2c
    ~StructureEvent() override = default;                                            // 0x08018b94
    void Update() override {}                                                        // 0x0801a4b4
    void HandleMessage(Entity* sender, u32 msg) override;                            // 0x08018bc0

 private:
    bool Run();  // 0x08018c18

    bool enabled_ = true;              // +0x2c
    const StructureEventDef* def_;     // +0x30
};

}  // namespace game
