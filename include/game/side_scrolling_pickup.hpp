// SideScrollingPickup (0x0802ea60..0x08030eec, 0x94 bytes, factory entry
// "Pickup"): something George collects. What it gives depends on its kind;
// some fly to their HUD counter first. Pickups are placed in the level or
// spawned from a template (a broken curious object leaves one; 50 bananas
// make an extra life). Hand-converted from the ROM; see
// src/game/side_scrolling_pickup.cpp.
#pragma once
#include "game/side_scrolling_object.hpp"

namespace game {

// What a pickup gives (inferred from PickedUp_Enter).
enum PickupKind : u32 {
    kPickupHealth = 0,    // AddHealth(value)
    kPickupBanana = 1,    // score += value; every 50 is an extra life
    kPickupKind2 = 2,     // player +0x124 += 10
    kPickupLife = 3,      // lives + 1 (a placed one is collected once)
    kPickupTimer = 4,     // starts HUD mode 4 (a countdown); vanishes 200 px from George
    kPickupKind5 = 5,     // nothing
    kPickupItem6 = 6,     // shown in the HUD
    kPickupScore7 = 7,    // score += value; drifts left
    kPickupItem8 = 8,     // shown in the HUD; drifts left
};

// Placed in the level.
struct PickupDef : PlacedObjectDef {
    u8  removeAfter;    // +0x14 gone once collected (else it stays, in its Active state)
    u8  pad15[3];
    Fixed speed;        // +0x18 when flying to the HUD
    u8  flyToHud;       // +0x1c
    u8  keepInMode2;    // +0x1d survives HUD mode 2
    u8  keepInMode4;    // +0x1e survives HUD mode 4
    s8  soundVariant;   // +0x1f
    u32 kind;           // +0x20
    s32 value;          // +0x24
};

// A spawned pickup's template (level data looked up by id).
struct PickupTemplate {
    u8  unknown_00[0x0a];
    u16 sprite;         // +0x0a
    u8  removeAfter;    // +0x0c
    u8  pad0d[3];
    Fixed speed;        // +0x10
    u8  flyToHud;       // +0x14
    u8  keepInMode2;    // +0x15
    u8  keepInMode4;    // +0x16
    s8  soundVariant;   // +0x17
    u32 kind;           // +0x18
    s32 value;          // +0x1c
};

class SideScrollingPickup : public SideScrollingObject {
 public:
    GAME_CLASS(SideScrollingPickup, SideScrollingObject)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0802ec2c
    // 0x0802ec70 (placed) and 0x0802eae4 (from a template).
    SideScrollingPickup(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type, const PickupDef* def);
    SideScrollingPickup(Fixed x, Fixed y, u8 layer, const PickupTemplate* t);
    ~SideScrollingPickup() override {}  // 0x0802eda8

    void Update() override;                                // 0x0802edec
    const char* GetStateName() const override { return sm_.name(); }  // 0x08030ed8
    void HandleMessage(Entity* sender, u32 msg) override;  // 0x0802f690
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x0802f050

    // 0x0802f428: collect it now (fly to the HUD, or straight to PickedUp).
    void Collect();

    // 0x0802edd4, once a frame (from 0x0802e65c): the clock banana frames follow.
    static void Tick() { sClock += sClockStep; }

 private:
    using SM = StateMachine<SideScrollingPickup>;
    enum Flag : u8 {
        kRemoveAfter = 1u << 0,
        kFlyToHud    = 1u << 1,
        kKeepInMode2 = 1u << 2,
        kKeepInMode4 = 1u << 3,
        kSpawned     = 1u << 4,  // made from a template: not tracked
        kCollecting  = 1u << 5,  // between PickedUp's enter and exit
    };

    void Init();             // the part both constructors share
    void ReadBox();          // 0x0802f328: the frame's type-4 box
    void AddHitBox();        // 0x0802f390
    void Vanish() { sm_.Change(this, kKillState); }  // (inlined)
    bool ShowsInHud() const { return kind_ == kPickupItem6 || kind_ == kPickupItem8; }
    void PinToScreen(Fixed sx, Fixed sy);

    void IdleState_Enter();              // 0x0802f7f4
    void IdleState_Update();             // 0x0802fad8
    void IdleState_Exit() {}             // 0x0802fdf4
    void KillState_Enter() { sprite_->SetHidden(true); }  // 0x08030e94
    void KillState_Update() { Destroy(); }                // 0x08030ea8
    void KillState_Exit() {}                              // 0x08030ebc
    void PickedUpState_Enter();          // 0x0802fdf8
    void PickedUpState_Update();         // 0x08030038
    void PickedUpState_Exit() { flags_74_ &= ~kCollecting; }  // 0x080302cc
    void FlyingToHUDState_Enter();       // 0x080302dc
    void FlyingToHUDState_Update();      // 0x08030b84
    void FlyingToHUDState_Exit() {}      // 0x08030e54
    void ActiveState_Enter() { sprite_->SetAnimation(1); }  // 0x08030e58
    void ActiveState_Update();           // 0x08030e68
    void ActiveState_Exit() {}           // 0x08030e90
    static const SM::State kIdleState, kKillState, kPickedUpState, kFlyingToHUDState, kActiveState;

    static s32 sClock;      // 0x03000058
    static s32 sClockStep;  // 0x03000054 (0x19)

    SM sm_;                      // +0x30
    s32 boxX_ = 0, boxY_ = 0;    // +0x64
    u32 boxW_ = 0, boxH_ = 0;    // +0x6c
    u8  flags_74_ = 0;           // +0x74 Flag
    u32 kind_;                   // +0x78 PickupKind
    s32 value_;                  // +0x7c
    s32 drift_ = 0;              // +0x80 pixels a frame (kinds 7 and 8), chosen once
    s16 soundVariant_;           // +0x84
    Fixed speed_;                // +0x88
    Fixed hudX_ = 0, hudY_ = 0;  // +0x8c where on screen it flies to
};

// 0x0802ea80: make a pickup of a kind (template id from the table at
// 0x0806cd20) at a position, and collect it at once if asked.
Entity* SpawnPickup(Fixed x, Fixed y, u8 layer, u8 kind, bool collectNow);

}  // namespace game
