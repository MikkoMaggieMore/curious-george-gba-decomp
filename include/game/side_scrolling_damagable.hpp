// SideScrollingBasicDamagable (0x0802a320..0x0802b910, 0x128 bytes, factory
// entry "BasicDamagable"): a breakable thing. Its look follows its hit points
// (the sprite's middle animations are damage stages); at zero it breaks,
// tells its targets and stays broken (its hit points are its saved state).
// Hand-converted from the ROM; see src/game/side_scrolling_damagable.cpp.
#pragma once
#include "game/placed_timer.hpp"
#include "game/side_scrolling_creature.hpp"

namespace game {

// Sprite animations: 0 breaking, 1 broken, 2 .. n-2 damage stages, n-1 idle.
struct BasicDamagableDef : PlacedObjectDef {
    u8  flag40;          // +0x14 sets Sprite::kFlag40
    u8  canBeHurt;       // +0x15
    s8  spriteLayer;     // +0x16 (negative: keep)
    u8  flipped;         // +0x17
    u16 hitPoints;       // +0x18 (whole points)
    u8  solid;           // +0x1a solid against body boxes
    u8  pad1b;
    TargetList onBroken; // +0x1c sent kMsgTrigger once broken
    s8  spritePriority;  // +0x24 (negative: keep)
    u8  breakOnTouch;    // +0x25 any touch breaks it
};

// A health bar for a damageable (0x48 bytes, vtable 0x02002eec,
// 0x08025fa0..0x08026464). Nothing makes one in this build, so its
// constructor is not in the ROM; the damageable only calls into it when one
// exists. The bar's sprite has one animation per fill level, the last one
// being the appear animation.
class DamageMeter {
 public:
    virtual ~DamageMeter();                                // slot 0 0x08025fa0
    virtual const char* GetStateName() const { return sm_.name(); }  // slot 1 0x08026460
    void Update() { sm_.Update(this); }                    // 0x08025ff0
    void SetValue(s32 hp);       // 0x08026040: picks the bar's frame
    void Hide();                 // 0x08026088
    void Disappear();            // 0x080260dc

 private:
    void AppearState_Enter();       // 0x080261fc
    void AppearState_Update();      // 0x08026218
    void AppearState_Exit() {}      // 0x0802634c
    void ActionState_Enter() { SetValue(value_); }  // 0x08026350
    void ActionState_Update() {}    // 0x08026360
    void ActionState_Exit() {}      // 0x08026364
    void DisappearState_Enter();    // 0x08026368
    void DisappearState_Update();   // 0x080263d4
    void DisappearState_Exit() {}   // 0x0802645c
    void GoneState_Enter() {}

    using SM = StateMachine<DamageMeter>;
    static const SM::State kAppearState, kActionState, kDisappearState, kGoneState;

    SM sm_;                    // +0x00
    Sprite* bar_ = nullptr;    // +0x34
    Sprite* frame_ = nullptr;  // +0x38 (optional)
    Fixed scale_ = 0;          // +0x3c fill levels per hit point (24.8)
    s32 value_ = 0;            // +0x40 hit points shown
    // +0x44 vptr
};

class SideScrollingBasicDamagable : public SideScrollingCreature {
 public:
    GAME_CLASS(SideScrollingBasicDamagable, SideScrollingCreature)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0802a354
    // 0x0802a394. Team 2; its hit points come from the saved state.
    SideScrollingBasicDamagable(Fixed x, Fixed y, u8 layer, u32* savedState, u16 type, const PlacedObjectDef* def);
    ~SideScrollingBasicDamagable() override { delete meter_; }  // 0x0802a648
    const char* GetStateName() const override { return sm_.name(); }  // 0x0802b8f0
    void SaveState(u32* out) const override { *out = u32(health_.hp); }  // 0x0802a340
    void HandleMessage(Entity* sender, u32 msg) override;    // 0x0802a784
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x0802a950
    void StepPhysics() override;                             // 0x0802a6a8
    void TakeDamage(s32 amount) override;                    // 0x0802b824
    void OnDeath() override;                                 // 0x0802b690
    void OnHurt() override;                                  // 0x0802b4b4

    // The persistence interface: hit points (24.8).
    static u32 SavedStateSize() { return 4; }                // 0x0802a348
    static void DefaultState(const PlacedObjectDef* def, u8* out) {  // 0x0802a34c
        *reinterpret_cast<u32*>(out) = u32(static_cast<const BasicDamagableDef*>(def)->hitPoints) << 8;
    }

 private:
    using SM = StateMachine<SideScrollingBasicDamagable>;
    void ZeroHealth() {
        health_.hp = health_.max < 0 ? health_.max : 0;
        if (health_.hp > 0) health_.flags &= ~1;
    }
    bool AnimationDone() { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }

    void IdleState_Enter() { sprite_->SetAnimation(idleAnim_); }  // 0x0802a99c
    void IdleState_Update() {}                 // 0x0802a9b4
    void IdleState_Exit() {}                   // 0x0802a9b8
    // The "Galactus" pair takes turns every 10 seconds between hurtable and
    // not. Nothing in this build turns it on (galactus_ is always 0).
    void IdleGalactusState_Enter();            // 0x0802a9bc
    void IdleGalactusState_Update();           // 0x0802aa24
    void IdleGalactusState_Exit() {}           // 0x0802abcc
    void InactiveState_Enter();                // 0x0802abd0
    void InactiveState_Update();               // 0x0802ac3c
    void InactiveState_Exit() {}               // 0x0802ade4
    void BreakingState_Enter() { sprite_->SetAnimation(0); }  // 0x0802ade8 (and a removed sound)
    void BreakingState_Update();               // 0x0802ae08
    void BreakingState_Exit() {}               // 0x0802afa4
    void DamageState_Enter() { sprite_->SetAnimation(u8(stage_ + 2)); }  // 0x0802afa8 (and a removed sound)
    void DamageState_Update();                 // 0x0802afd0
    void DamageState_Exit() {}                 // 0x0802b48c
    void DestroyedState_Enter() {              // 0x0802b490
        sprite_->SetAnimation(1);
        flags_9b_ &= ~0x80;  // no body box from the frames
    }
    void DestroyedState_Update() {}            // 0x0802b4ac
    void DestroyedState_Exit() {}              // 0x0802b4b0
    static const SM::State kIdleState, kIdleGalactusState, kInactiveState, kBreakingState, kDamageState,
        kDestroyedState;

    SM sm_;                                // +0xd8
    u8 breakOnTouch_;                      // +0x10e
    u8 galactus_ = 0;                      // +0x110
    const BasicDamagableDef* def_;         // +0x114
    DamageMeter* meter_ = nullptr;         // +0x118 (never made in this build)
    u8 stage_ = 0;                         // +0x11c damage stage shown
    u8 stages_ = 1;                        // +0x11d number of damage animations
    u8 idleAnim_ = 3;                      // +0x11e
    Countdown timer_{};                    // +0x120 the Galactus states' turns
};

}  // namespace game
