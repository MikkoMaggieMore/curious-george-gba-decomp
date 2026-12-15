// SideScrollingTrap (factory entry "Trap"): a hazard that waits for a message,
// plays a start animation, optionally holds for a set time, plays an end
// animation and tells its targets it is done. Hand-converted from the ROM; see
// src/game/side_scrolling_trap.cpp.
#pragma once
#include "game/placed_timer.hpp"  // Countdown
#include "game/side_scrolling_creature.hpp"
#include "game/sound.hpp"

namespace game {

struct TrapDef : PlacedObjectDef {   // sprite resource at +0x0a
    u8  skipHold;        // +0x14 go straight from the start to the end animation
    u8  solid;           // +0x15 sets two body flags (Body::kBit6, kBit7; meaning not recovered)
    u8  damage;          // +0x16 whole hit points dealt per touch
    u8  pad;
    Fixed holdTime;      // +0x18 seconds, 24.8
    TargetList onDone;   // +0x1c sent kMsgTrigger after the end animation
};

// The logic of the trap (0x08002570..0x08003258, vtable 0x02000190). In the ROM
// it is a base class with no type name of its own (its vtable reuses the
// creature's Cast and GetClassName); SideScrollingTrap is its only subclass.
// The name is ours.
class SideScrollingTrapBase : public SideScrollingCreature {
 public:
    // 0x08002f1c. Starts with 100 hit points and cannot be hurt.
    SideScrollingTrapBase(u8 team, Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                          const TrapDef* def);
    ~SideScrollingTrapBase() override { StopSound(&sound_); }  // 0x080030ac
    void Update() override;                                   // 0x080031cc
    const char* GetStateName() const override { return sm_.name(); }  // 0x08003258
    void SaveState(u32*) const override {}                    // 0x08002570
    void HandleMessage(Entity* sender, u32 msg) override;     // 0x080030f8
    void OnDeath() override {}                                // 0x08003244
    void OnHurt() override {}                                 // 0x08003240

 protected:
    // Damage dealt through the Attacker part (its slot 1 is 0x08003248).
    class TrapAttacker : public Attacker {
     public:
        explicit TrapAttacker(const TrapDef* d) : def(d) {}
        s32 DamageTo(Health*) override { return s32(def->damage) << 8; }
        const TrapDef* def;
    };

 private:
    using SM = StateMachine<SideScrollingTrapBase>;
    void IdleState_Enter() { sprite_->SetAnimation(4); }        // 0x0800257c
    void IdleState_Update();                                    // 0x08002d88
    void IdleState_Exit() { triggered_ = 0; }                   // 0x0800258c
    void ActiveStartState_Enter();                              // 0x08002598
    void ActiveStartState_Update();                             // 0x08002a84
    void ActiveStartState_Exit() {}                             // 0x080025b4
    void ActiveHoldState_Enter();                               // 0x08002854
    void ActiveHoldState_Update();                              // 0x080028e8
    void ActiveHoldState_Exit() { holdDone_ = 0; }              // 0x0800286c
    void ActiveEndState_Enter() { sprite_->SetAnimation(2); }   // 0x080025b8
    void ActiveEndState_Update();                               // 0x080025e4
    void ActiveEndState_Exit() {                                // 0x080025c8
        unknown110_ = 0;
        StopSound(&sound_);
    }
    void TickHold();       // 0x0800287c
    void TrackFrame();     // 0x08003138
    bool AnimationDone() const { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }

    static const SM::State kIdleState, kActiveStartState, kActiveHoldState, kActiveEndState;

    SM sm_;                       // +0xd8
    u8 lastFrame_ = 0;            // +0x10c
    u8 lastAnimation_ = 0xff;     // +0x10d
    u8 triggered_ = 0;            // +0x10e set by a message while idle
    u8 holdDone_ = 0;             // +0x10f
    u8 unknown110_ = 0;           // +0x110 only ever cleared
    const TrapDef* def_;          // +0x114
    Countdown hold_;              // +0x118
    u8 skipHold_;                 // +0x120
    u8 unknown121_ = 0;           // +0x121
    SoundHandle sound_ = nullptr; // +0x124 never set (the start sound's handle is dropped)
    TrapAttacker trapAttacker_{def_};  // installed as the creature's Attacker part
};

class SideScrollingTrap : public SideScrollingTrapBase {
 public:
    GAME_CLASS(SideScrollingTrap, SideScrollingCreature)
    // 0x0804bcf4 (object size 0x128).
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);
    // 0x0804bd34: team 2 (hurts everyone); no gravity.
    SideScrollingTrap(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type, const PlacedObjectDef* def);
    ~SideScrollingTrap() override {}  // 0x08069efc
};

// 0x0800bb70: the sound a trap sprite makes when it springs (resources 0x25..0x28),
// or null for other sprites.
SoundHandle PlayTrapSound(u16 resource);

}  // namespace game
