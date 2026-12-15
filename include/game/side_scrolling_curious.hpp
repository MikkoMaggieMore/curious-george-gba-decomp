// SideScrollingCuriousObject (0x0802cd58..0x0802da0c, 0x114 bytes, factory
// entry "CuriousObject"): something George is curious about. A "!" marker
// floats over it; hit it (or send kMsgDestroyA) and it breaks with a sound,
// tells its targets, and the marker turns into a pickup. Its hit points are
// its saved state, so a broken one stays broken. Hand-converted from the ROM;
// see src/game/side_scrolling_curious.cpp.
#pragma once
#include "game/side_scrolling_creature.hpp"
#include "game/side_scrolling_pickup.hpp"

namespace game {

struct CuriousObjectDef : PlacedObjectDef {  // sprite resource at +0x0a (picks the sounds)
    u8  flipped;            // +0x14
    u8  pad[3];
    TargetList onBroken;    // +0x18 sent kMsgTrigger after the break animation
    u32 pickup;             // +0x20 low byte: kind of pickup the marker leaves
};

class SideScrollingCuriousObject : public SideScrollingCreature {
 public:
    GAME_CLASS(SideScrollingCuriousObject, SideScrollingCreature)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0802cd8c
    // 0x0802cdcc. Team 2; its hit points come from the saved state.
    SideScrollingCuriousObject(Fixed x, Fixed y, u8 layer, u32* savedState, u16 type, const PlacedObjectDef* def);
    ~SideScrollingCuriousObject() override {  // 0x0802cf40
        if (marker_) marker_->Release();
    }
    const char* GetStateName() const override { return sm_.name(); }  // 0x0802d9e8
    void SaveState(u32* out) const override { *out = u32(health_.hp); }  // 0x0802cd78
    void HandleMessage(Entity* sender, u32 msg) override;    // 0x0802d0b8
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x0802d284
    void StepPhysics() override;                             // 0x0802cfa0
    void TakeDamage(s32) override { OnDeath(); }             // 0x0802d9cc: any hit breaks it
    void OnDeath() override { if (health_.hp > 0) sm_.Change(this, kBreakingState); }  // 0x0802d844
    void OnHurt() override { if (health_.hp > 0) sm_.Change(this, kBreakingState); }   // 0x0802d6c0
    void OnFrameEvent(const SpritePoint* ev) override;       // 0x0802d2dc

    // The persistence interface: hit points, initially 1.
    static u32 SavedStateSize() { return 4; }                                       // 0x0802cd80
    static void DefaultState(const PlacedObjectDef*, u8* out) {                     // 0x0802cd84
        *reinterpret_cast<u32*>(out) = 0x100;
    }

 private:
    using SM = StateMachine<SideScrollingCuriousObject>;
    void IdleState_Enter();                    // 0x0802d364
    void IdleState_Update() {}                 // 0x0802d3d8
    void IdleState_Exit() {}                   // 0x0802d3dc
    void BreakingState_Enter();                // 0x0802d3e0
    void BreakingState_Update();               // 0x0802d4fc
    void BreakingState_Exit() {}               // 0x0802d698
    void DestroyedState_Enter() {              // 0x0802d69c
        sprite_->SetAnimation(1);
        flags_9b_ &= ~0x80;  // no body box from the frames
    }
    void DestroyedState_Update() {}            // 0x0802d6b8
    void DestroyedState_Exit() {}              // 0x0802d6bc
    static const SM::State kIdleState, kBreakingState, kDestroyedState;

    // Hit points to zero, as TakeDamage's death branch does it (inlined).
    void ZeroHealth() {
        health_.hp = health_.max < 0 ? health_.max : 0;
        if (health_.hp > 0) health_.flags &= ~1;
    }
    const CuriousObjectDef* def() const { return def_; }

    SM sm_;                        // +0xd8
    const CuriousObjectDef* def_;  // +0x10c
    Sprite* marker_ = nullptr;     // +0x110 the "!" over it
};

}  // namespace game
