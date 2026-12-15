// SideScrollingProjectile (0x080492d8..0x0804aa48, 0x164 bytes, no factory
// entry: NPCs and George fire them): something thrown or shot. Its level data
// picks one of twelve ways of moving; it explodes when it hits something
// (or a wall, or when its time runs out). Hand-converted from the ROM; see
// src/game/side_scrolling_projectile.cpp.
#pragma once
#include "game/placed_timer.hpp"
#include "game/side_scrolling_creature.hpp"
#include "game/sound.hpp"

namespace game {

// How a projectile moves (+0x10 of its data; names inferred from the code).
enum ProjectilePattern : u8 {
    kProjectileSlowDown = 0,   // starts at its launch speed and slows to a stop (also 6, 7, 9)
    kProjectileStraight = 1,   // eases to its speed along its direction (also 3)
    kProjectileLob = 2,        // thrown in an arc that lands near George
    kProjectileStraight3 = 3,
    kProjectileHoming = 4,     // steers at George for two seconds
    kProjectileAimed = 5,      // flies at where George is
    kProjectileFixed = 8,      // keeps its launch velocity
    kProjectileFlipRotate = 10,  // plays its spin back and forth on the spot
    kProjectileFall = 11,      // accelerates from rest to reach George, with a trail
};

struct ProjectileDef {
    u8  unknown_00[0x0a];
    u16 sprite;               // +0x0a
    Fixed accel;              // +0x0c how fast the velocity eases to its target
    u32 pattern;              // +0x10 ProjectilePattern (low byte)
    s32 damage;               // +0x14
    u8  explodeWhenAnimDone;  // +0x18
    u8  killOffScreen;        // +0x19
    u8  rank;                 // +0x1a the lower of two colliding projectiles survives
    u8  explodeOnHit;         // +0x1b
    u8  passThrough;          // +0x1c through walls (and may start inside one)
    u8  pad1d[3];
    Fixed launchSpeed;        // +0x20
    Fixed speed;              // +0x24 target speed
    Fixed lifetime;           // +0x28 seconds, 24.8
    s32 accelJitter;          // +0x2c random +-
    s32 speedJitter;          // +0x30 random +-
};

class SideScrollingProjectile : public SideScrollingCreature {
 public:
    GAME_CLASS(SideScrollingProjectile, SideScrollingCreature)
    // 0x0804939c. Health 1, no object type.
    SideScrollingProjectile(const Position& pos, const Position& dir, u8 layer, const ProjectileDef* def,
                            u8 team);
    ~SideScrollingProjectile() override {  // 0x0804968c
        StopSound(&loopSound_);
        StopSound(&launchSound_);
    }
    const char* GetStateName() const override { return sm_.name(); }  // 0x0804aa28
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x08049cf4
    void StepPhysics() override;                                       // 0x0804999c
    Position vf23() const override;                                    // 0x08049890: push on what it hits
    void OnDeath() override {}                                         // 0x08049cf0
    void OnHurt() override {}                                          // 0x08049cec
    virtual void Explode() {                                           // slot 43 0x080496e0
        if (!sm_.Is(kExplodingState)) sm_.Change(this, kExplodingState);
    }
    // slot 44 0x0804aa10: move the body so its left edge is at p.x and its middle at p.y.
    virtual void PlaceBodyAt(const Position& p) {
        body_->x = p.x;
        body_->y = p.y - (body_->height << 7);
    }

    void SetDamage(s32 d) { damage_ = d; }   // 0x08049878
    s32 damage() const { return damage_; }
    u8 rank() const { return rank_; }        // 0x08049990

 private:
    using SM = StateMachine<SideScrollingProjectile>;
    static s32 Jitter(s32 range);   // 0x08049d80: uniform in [-range, range - 1], 0 if range < 1
    void SetUpMotion();             // 0x08049db4
    void KillIfOffScreen() {        // 0x0804a414
        if (killOffScreen_ && OffScreen()) Kill();
    }
    Position AimAtPlayer() const;   // George's position (raised by his height) less mine
    bool HitSomething() const { return (body_->flags & Body::kContactMask) != 0; }
    bool AnimationDone() { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }

    void MovingState_Enter();       // 0x0804a43c
    void MovingState_Update();      // 0x0804a470
    void MovingState_Exit();        // 0x0804a4dc
    void HomingState_Enter() {      // 0x0804a504
        homing_.remaining.SetFrames(120);
        sprite_->RestartAnimation(1);
    }
    void HomingState_Update();      // 0x0804a524
    void HomingState_Exit() {}      // 0x0804a84c
    void FlipRotateState_Enter() {  // 0x0804a850
        sprite_->RestartAnimation(1);
        sprite_->SetFrame(u8(sprite_->FrameCount() >> 1));
    }
    void FlipRotateState_Update();  // 0x0804a880
    void FlipRotateState_Exit() {}  // 0x0804a918
    void ExplodingState_Enter();    // 0x0804a91c
    void ExplodingState_Update() {  // 0x0804a9d4
        if (AnimationDone()) Kill();
    }
    void ExplodingState_Exit() {}   // 0x0804a9f4
    static const SM::State kMovingState, kHomingState, kFlipRotateState, kExplodingState;

    // A lob's horizontal reach and its speed factor (0x030000a0 / 0x0300009c,
    // set by a static constructor).
    static Fixed sLobMaxX;  // 0xa000
    static s32 sLobFactor;  // 13

    SoundHandle launchSound_ = nullptr;  // +0xd0 (the creature's spare word; never set in this build)
    SM sm_;                          // +0xd8
    Position dir_;                   // +0x10c
    Fixed speed_;                    // +0x114
    Fixed launchSpeed_;              // +0x118
    Fixed accel_;                    // +0x11c
    u8 explodeOnHit_;                // +0x120
    u8 explodeWhenAnimDone_;         // +0x121
    u8 pattern_;                     // +0x122
    s32 damage_;                     // +0x124
    // Its Attacker part (vtable 0x02004b4c) deals damage_ (0x08049884).
    VariableAttacker damageAttacker_{&damage_};
    u8 passThrough_;                 // +0x128
    u8 rank_;                        // +0x129
    u8 killOffScreen_;               // +0x12a
    Countdown homing_{};             // +0x12c
    Countdown lifetime_{};           // +0x134
    Position vel_{};                 // +0x13c
    Position accelStep_{};           // +0x144
    Position targetVel_{};           // +0x14c
    bool loopStarted_ = false;       // +0x154
    const ProjectileDef* def_;       // +0x15c
    SoundHandle loopSound_ = nullptr;  // +0x160 (never set in this build)
};

}  // namespace game
