// Small side-scrolling objects: the end-of-level marker, one-shot particle
// effects and the rising bubbles. Hand-converted from the ROM; see
// src/game/side_scrolling_misc.cpp.
#pragma once
#include "game/side_scrolling_creature.hpp"

namespace game {

// SideScrollingEndLevel (0x0802da18..0x0802db6a, 0xe0 bytes, factory entry
// "SideScrollingEndLevel"): when the player touches it, it tells its targets the
// level is done, once. "Done" lives in the object's saved state, so it is not
// sent again after a reload.
struct EndLevelDef : PlacedObjectDef {
    TargetList onReached;  // +0x14 sent kMsgTrigger
};
// It has no type name of its own: Cast and GetClassName are the creature's.
class SideScrollingEndLevel : public SideScrollingCreature {
 public:
    // 0x0802da1c. savedState points at the object's saved byte (non-zero once reached).
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);
    SideScrollingEndLevel(Fixed x, Fixed y, u8 layer, u8* reached, u16 type,
                          const PlacedObjectDef* def);  // 0x0802da5c
    ~SideScrollingEndLevel() override {}                // 0x0802dad0
    void Update() override { SideScrollingCreature::Update(); }  // 0x0802db60
    void SaveState(u32*) const override {}              // 0x0802da18: the flag is written in place
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x0802db14

 private:
    u8* reached_;               // +0xd8
    const EndLevelDef* def_;    // +0xdc
};

// SideScrollingRespawnPoint (0x0804aa4c..0x0804b440, 0x118 bytes, factory entry
// "SideScrollingRespawn"): a checkpoint (sprite 0x56). Touching it makes it
// George's respawn position. Its saved byte remembers it was reached.
struct RespawnPointDef : PlacedObjectDef {
    TargetList onReached;    // +0x14 sent kMsgTrigger when George first touches it
    TargetList onRespawned;  // +0x1c sent kMsgTrigger when George comes back here
};
class SideScrollingRespawnPoint : public SideScrollingCreature {
 public:
    GAME_CLASS(SideScrollingRespawnPoint, SideScrollingCreature)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0804aa7c
    // 0x0804aabc. Picks its first state from where George is.
    SideScrollingRespawnPoint(Fixed x, Fixed y, u8 layer, u8* reached, u16 type, const PlacedObjectDef* def);
    ~SideScrollingRespawnPoint() override {}  // 0x0804ad34
    void Update() override;                   // 0x0804adac
    const char* GetStateName() const override { return sm_.name(); }  // 0x0804b424
    void SaveState(u32*) const override {}    // 0x0804aa78: the flag is written in place
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x0804ad78

    // The persistence interface: one byte, initially 0.
    static u32 SavedStateSize() { return 4; }                           // 0x0804aa6c
    static void DefaultState(const PlacedObjectDef*, u8* out) { *out = 0; }  // 0x0804aa70

 private:
    using SM = StateMachine<SideScrollingRespawnPoint>;
    void IdleState_Enter() { sprite_->SetAnimation(1); }    // 0x0804b290
    void IdleState_Update();                                // 0x0804b2a0
    void IdleState_Exit() {}                                // 0x0804b420
    void TriggeredState_Enter();                            // 0x0804ae64
    void TriggeredState_Update();                           // 0x0804af20
    void TriggeredState_Exit() {}                           // 0x0804b0a8
    void ActiveState_Enter() { sprite_->SetAnimation(0); }  // 0x0804b0ac
    void ActiveState_Update() {}                            // 0x0804b0bc
    void ActiveState_Exit() {}                              // 0x0804b0c0
    void RespawnState_Enter();                              // 0x0804b0c4
    void RespawnState_Update();                             // 0x0804b0e4
    void RespawnState_Exit() {}                             // 0x0804b28c
    static const SM::State kIdleState, kTriggeredState, kActiveState, kRespawnState;
    // Where George stands when he respawns here: 8 pixels above the point.
    Position RespawnSpot() const { return {GetX(), GetY() - ToFixed(8)}; }

    u8* reached_;                    // +0xd8
    const RespawnPointDef* def_;     // +0xdc
    u8 touched_ = 0;                 // +0xe0 set by OnTouch, cleared each frame
    u8 sentRespawned_ = 0;           // +0xe1
    SM sm_;                          // +0xe4
};

// SideScrollingParticleEffect (0x0802e978..0x0802ea58): plays one animation of a
// sprite once and removes itself when it ends. Made by code, not placed.
class SideScrollingParticleEffect : public SideScrollingObject {
 public:
    GAME_CLASS(SideScrollingParticleEffect, SideScrollingObject)
    SideScrollingParticleEffect(u16 resource, Fixed x, Fixed y, u8 layer, u8 animation);  // 0x0802e998
    ~SideScrollingParticleEffect() override {}  // 0x0802e9ec
    // 0x0802ea18: the sprite system runs the animation; this only waits for its end.
    void Update() override {
        if (Finished()) Kill();
    }
    bool Finished() const { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }  // 0x0802ea38
};

// SideScrollingFloatingBubble (0x0802db6c..0x0802dc94): a bubble (resource 0x1a)
// that rises at a fixed speed and pops near the top of the screen. It touches
// nothing. Made by code, not placed.
class SideScrollingFloatingBubble : public SideScrollingCreature {
 public:
    // Its Cast skips SideScrollingCreature (as in the ROM).
    GAME_CLASS(SideScrollingFloatingBubble, SideScrollingObject)
    SideScrollingFloatingBubble(Fixed x, Fixed y, u8 layer);  // 0x0802db8c
    ~SideScrollingFloatingBubble() override {}                // 0x0802dbf8
    void OnTouch(HitBox*, SideScrollingCreature*, HitBox*) override {}  // 0x0802dc7c
    void StepPhysics() override;                              // 0x0802dc3c

    static constexpr s16 kRiseSpeed = -0x1cc;  // 8.8 pixels per frame (about 1.8 up)
    static constexpr Fixed kPopHeight = ToFixed(60);  // screen y where it pops
};

}  // namespace game
