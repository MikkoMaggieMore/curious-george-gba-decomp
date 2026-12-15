// The chase sequences: something runs away in the background while George
// follows; a HUD track shows both. Hand-converted from the ROM; see
// src/game/side_scrolling_chase.cpp.
#pragma once
#include "game/side_scrolling_creature.hpp"

namespace game {

// A HUD icon that slides along a straight track as an entity's world x goes
// from trackStart to trackEnd (0x08026510..0x0802673c, 0x48 bytes, vtable
// 0x02002f24; no type name: the name is ours). It sets reached() once the
// entity is past the end, and removes itself when the entity goes away.
class ChaseIcon : public EngineListObject {
 public:
    // 0x08026510. from / to: ends of the track on screen (24.8).
    ChaseIcon(u16 resource, Fixed fromX, Fixed fromY, Fixed toX, Fixed toY, EngineListObject* target,
              Fixed trackStart, Fixed trackEnd);
    ~ChaseIcon() override {  // 0x08026598
        if (sprite_) sprite_->Release();
    }
    void Update() override;  // 0x080265d8
    bool reached() const { return reached_ != 0; }  // 0x0802673c

 private:
    u8 reached_ = 0;            // +0x1c
    Sprite* sprite_;            // +0x20
    Fixed fromX_, fromY_;       // +0x2c
    Fixed toX_, toY_;           // +0x34
    EngineListObject* target_;  // +0x3c
    Fixed trackStart_;          // +0x40 world x
    Fixed trackEnd_;            // +0x44
};

// The level data of a chaseable: its sprite picks the HUD icon (1 and 2).
struct ChaseableDef : PlacedObjectDef {
    TargetList onCaught;  // +0x14 sent kMsgTrigger when it gets away (see IdleState_Update)
};

// SideScrollingBackgroundChaseable (0x08028a38..0x080291b8, 0x120 bytes, factory
// entry "Chaseable"): runs right in the background at a fixed speed. If its
// HUD icon reaches the end of the track it got away: George loses all his
// hit points. kMsgChaseStop stops it.
class SideScrollingBackgroundChaseable : public SideScrollingCreature {
 public:
    // Its Cast skips SideScrollingCreature (as in the ROM).
    GAME_CLASS(SideScrollingBackgroundChaseable, SideScrollingObject)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x08028a58
    SideScrollingBackgroundChaseable(Fixed x, Fixed y, u32 savedState, u16 type,
                                     const PlacedObjectDef* def);  // 0x08028a98
    ~SideScrollingBackgroundChaseable() override;                  // 0x08028cfc
    const char* GetStateName() const override { return sm_.name(); }  // 0x0802919c
    void StepPhysics() override;                                   // 0x08028d6c
    void HandleMessage(Entity* sender, u32 msg) override;          // 0x08028e20

    static constexpr s16 kRunSpeed = 0x99;  // 8.8 pixels per frame

 private:
    using SM = StateMachine<SideScrollingBackgroundChaseable>;
    void IdleState_Enter() {}                    // 0x08028fa4
    void IdleState_Update();                     // 0x08028fa8
    void IdleState_Exit() {}                     // 0x08029174
    void StoppedState_Enter() { sprite_->Hold(); }   // 0x08029178
    void StoppedState_Update() { body_->vx = 0; }    // 0x0802918c
    void StoppedState_Exit() {}                      // 0x08029198
    static const SM::State kIdleState, kStoppedState;

    Sprite* track_ = nullptr;       // +0xd8 the HUD track
    ChaseIcon* icon_ = nullptr;     // +0xdc this object on the track
    ChaseIcon* playerIcon_ = nullptr;  // +0xe0 George on the track
    TargetList onCaught_;           // +0xe4 copy of the level data's list
    SM sm_;                         // +0xec
};

}  // namespace game
