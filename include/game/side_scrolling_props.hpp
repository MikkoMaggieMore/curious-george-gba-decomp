// Side-scrolling props George uses: trampolines, ropes, and the walker that
// cutscenes move along. Hand-converted from the ROM; see
// src/game/side_scrolling_props.cpp.
#pragma once
#include "game/side_scrolling_creature.hpp"

namespace game {

// SideScrollingTrampoline (0x0804b738..0x0804bccc, 0x10c bytes, factory entry
// "Trampoline"): when George lands on its spring box (frame box type 6) it asks
// him to bounce and plays its bounce animation once.
class SideScrollingTrampoline : public SideScrollingCreature {
 public:
    // Its Cast skips SideScrollingCreature (as in the ROM).
    GAME_CLASS(SideScrollingTrampoline, SideScrollingObject)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0804b758
    SideScrollingTrampoline(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                            const PlacedObjectDef* def);  // 0x0804b798
    ~SideScrollingTrampoline() override {}                // 0x0804b870
    const char* GetStateName() const override { return sm_.name(); }  // 0x0804bcb0
    void StepPhysics() override {                         // 0x0804b8b4
        sm_.Update(this);
        SideScrollingCreature::StepPhysics();
    }
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x0804b924

    static constexpr u8 kSpringBox = 6;

 private:
    using SM = StateMachine<SideScrollingTrampoline>;
    void IdleState_Enter() { sprite_->SetAnimation(1); }    // 0x0804bafc
    void IdleState_Update() {}                              // 0x0804bb0c
    void IdleState_Exit() {}                                // 0x0804bb10
    void BounceState_Enter() { sprite_->SetAnimation(0); }  // 0x0804bb14
    void BounceState_Update();                              // 0x0804bb24
    void BounceState_Exit() {}                              // 0x0804bcac
    static const SM::State kIdleState, kBounceState;

    SM sm_;  // +0xd8
};

// SideScrollingAutoWalker (0x08028350..0x08028a30, 0x11c bytes, factory entry
// "AutoWalker"): walks right at one pixel a frame until it passes a screen x,
// then waits. kMsgWalkerWait stops it; any other message is a new x to walk to.
class SideScrollingAutoWalker : public SideScrollingCreature {
 public:
    // Its Cast skips SideScrollingCreature (as in the ROM).
    GAME_CLASS(SideScrollingAutoWalker, SideScrollingObject)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x08028370
    SideScrollingAutoWalker(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                            const PlacedObjectDef* def);  // 0x080283b0
    ~SideScrollingAutoWalker() override {}                // 0x08028488
    const char* GetStateName() const override { return sm_.name(); }  // 0x08028a14
    void StepPhysics() override {                         // 0x080284cc
        sm_.Update(this);
        SideScrollingCreature::StepPhysics();
    }
    void HandleMessage(Entity* sender, u32 msg) override;  // 0x08028544

 private:
    using SM = StateMachine<SideScrollingAutoWalker>;
    void WaitingState_Enter() { sprite_->SetAnimation(3); }  // 0x08028844
    void WaitingState_Update() { body_->vx = 0; }            // 0x08028854
    void WaitingState_Exit() {}                              // 0x08028860
    void WalkingState_Enter() { sprite_->SetAnimation(2); }  // 0x08028864
    void WalkingState_Update();                              // 0x08028874
    void WalkingState_Exit() {}                              // 0x08028a10
    static const SM::State kWaitingState, kWalkingState;

    u32 stopX_ = 320;  // +0xe4 screen pixels
    SM sm_;            // +0xe8
};

// SideScrollingBalloon (0x080291c0..0x0802a318, 0x118 bytes, factory entry
// "Balloon"): George grabs it from below and floats up with it. It pops on
// spiky or solid tiles, on enemies, or when let go (it then rises until it
// hits something), and grows back where it started.
class SideScrollingBalloon : public SideScrollingCreature {
 public:
    GAME_CLASS(SideScrollingBalloon, SideScrollingCreature)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x080291e0
    SideScrollingBalloon(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                         const PlacedObjectDef* def);  // 0x08029220
    ~SideScrollingBalloon() override {}                // 0x0802932c
    const char* GetStateName() const override { return sm_.name(); }  // 0x0802a2fc
    void StepPhysics() override {                      // 0x08029370
        sm_.Update(this);
        SideScrollingCreature::StepPhysics();
    }
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x080293e8

    static constexpr u8 kGrabBox = 4;
    static constexpr s16 kRiseSpeed = -0x400;  // when let go, 8.8 pixels per frame

 private:
    using SM = StateMachine<SideScrollingBalloon>;
    void IdleState_Enter();                              // 0x0802977c
    void IdleState_Update() {}                           // 0x080297c0
    void IdleState_Exit() {}                             // 0x080297c4
    void FloatingWithPlayerState_Enter();                // 0x080297c8
    void FloatingWithPlayerState_Update();               // 0x08029974
    void FloatingWithPlayerState_Exit() {}               // 0x08029dc0
    void FloatingWithoutPlayerState_Enter() { floating_ = 1; }  // 0x08029dc4
    void FloatingWithoutPlayerState_Update();            // 0x08029dcc
    void FloatingWithoutPlayerState_Exit() {}            // 0x08029f60
    void PoppedState_Enter();                            // 0x08029f64
    void PoppedState_Update();                           // 0x08029fa0
    void PoppedState_Exit() {}                           // 0x0802a2f8
    void AppearState_Enter();                            // 0x0802a13c
    void AppearState_Update();                           // 0x0802a170
    void AppearState_Exit() {}                           // 0x0802a138
    static const SM::State kIdleState, kFloatingWithPlayerState, kFloatingWithoutPlayerState,
        kPoppedState, kAppearState;
    static bool PopsOn(u8 tile) { return tile == 1 || tile == 2 || tile == 5 || tile == 10 || tile == 11; }
    bool AnimationDone() const { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }

    u8 floating_ = 0;  // +0xd8
    Fixed homeX_;      // +0xdc body position it grows back at
    Fixed homeY_;      // +0xe0
    SM sm_;            // +0xe4
};

// The state of a rope, kept in the level's persistent-object storage so it
// survives reloads (0x24 bytes; the factory passes a pointer to it). Angles
// and speeds are 16.16 degrees.
struct RopeState {
    u32 resource;   // +0x00 sprite resource
    s32 angle;      // +0x04 0 hangs straight down; the sprite shows -90..+90
    s32 speed;      // +0x08 degrees per frame
    s32 stiffness;  // +0x0c pull back towards 0 per degree of angle
    s32 maxSpeed;   // +0x10
    s32 push;       // +0x14 added by Push()
    s32 damping;    // +0x18 taken off the speed each frame
    s32 pumpScale;  // +0x1c scales Pump()
    u32 length;     // +0x20 pixels (passed to the player)
};
struct RopeDef : PlacedObjectDef {  // sprite resource at +0x0a
    s32 push;        // +0x14 24-bit signed
    s32 speed;       // +0x18 initial speed, scaled << 8
    s32 damping;     // +0x1c 24-bit signed
    u8  length;      // +0x20
    u8  pad[3];
    s32 maxSpeed;    // +0x24 scaled << 8
    s32 pumpScale;   // +0x28 24-bit signed
    s32 stiffness;   // +0x2c 24-bit signed
};

// SideScrollingRope (0x0804b448..0x0804b730, 0x38 bytes, factory entry
// "Rope_SS"): a damped pendulum. Its sprite has one frame per angle step and is
// held (it never animates on its own). George grabs and pumps it.
class SideScrollingRope : public SideScrollingObject {
 public:
    GAME_CLASS(SideScrollingRope, SideScrollingObject)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0804b520
    SideScrollingRope(u16 resource, Fixed x, Fixed y, u8 layer, RopeState* state, u16 type);  // 0x0804b468
    ~SideScrollingRope() override {}  // 0x08069ec4
    void Update() override;           // 0x0804b55c
    // 0x0804b4d8: a checkpoint keeps the rope at rest.
    void SaveState(u32* out) const override {
        auto* s = reinterpret_cast<RopeState*>(out);
        s->speed = 0;
        s->angle = 0;
    }

    // The persistence interface.
    static u32 SavedStateSize() { return sizeof(RopeState); }       // 0x0804b4e0
    static void DefaultState(const PlacedObjectDef* def, u8* out);  // 0x0804b4e4

    // Used by the player.
    void Pump(s32 amount, s32 scale) {   // 0x0804b6a4
        state_->speed += FixMul16(FixMul16(amount, state_->pumpScale), scale);
    }
    void Push(bool right) { state_->speed += right ? state_->push : -state_->push; }  // 0x0804b6f0
    s32 Angle() const { return state_->angle; }    // 0x0804b708
    s32 Speed() const { return state_->speed; }    // 0x0804b710
    u32 Length() const { return state_->length; }  // 0x0804b718

 private:
    void Swing();      // 0x0804b5dc
    void ShowAngle();  // 0x0804b57c
    void Carry();      // 0x0804b688

    s32 framesPerDegree_;  // +0x30 16.16
    RopeState* state_;     // +0x34
};

}  // namespace game
