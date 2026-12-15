// SideScrollingProjectile, hand-converted from the ROM.
#include "game/side_scrolling_projectile.hpp"

namespace game {

const char* const SideScrollingProjectile::kTypeName = "SideScrollingProjectile";

using Projectile = SideScrollingProjectile;
const Projectile::SM::State Projectile::kMovingState = {
    &Projectile::MovingState_Enter, &Projectile::MovingState_Update, &Projectile::MovingState_Exit,
    "MovingState"};
const Projectile::SM::State Projectile::kHomingState = {
    &Projectile::HomingState_Enter, &Projectile::HomingState_Update, &Projectile::HomingState_Exit,
    "HomingState"};
const Projectile::SM::State Projectile::kFlipRotateState = {
    &Projectile::FlipRotateState_Enter, &Projectile::FlipRotateState_Update, &Projectile::FlipRotateState_Exit,
    "FlipRotateState"};
const Projectile::SM::State Projectile::kExplodingState = {
    &Projectile::ExplodingState_Enter, &Projectile::ExplodingState_Update, &Projectile::ExplodingState_Exit,
    "ExplodingState"};

Fixed Projectile::sLobMaxX = 0xa000;
s32 Projectile::sLobFactor = 13;

namespace {

// Bit-by-bit integer square root (inlined in the ROM, 16 steps).
u32 IntSqrt(u32 v) {
    u32 root = 0, rem = 0;
    for (int i = 0; i < 16; ++i) {
        root <<= 1;
        rem = (rem << 2) | (v >> 30);
        v <<= 2;
        if (rem >= root * 2 + 1) {
            rem -= root * 2 + 1;
            ++root;
        }
    }
    return root;
}

// Move value toward target by at most step.
s32 Approach(s32 value, s32 target, s32 step) {
    if (value == target) return value;
    if (target < value) {
        value -= step;
        if (value < target) value = target;
    } else {
        value += step;
        if (value > target) value = target;
    }
    return value;
}

Entity::Position Scale(const Entity::Position& v, Fixed k) { return {FixMul(v.x, k), FixMul(v.y, k)}; }

}  // namespace

s32 Projectile::Jitter(s32 range) {
    if (range < 1) return 0;
    return Random::Instance()->Range(0, range * 2 - 1) - range;
}

Projectile::SideScrollingProjectile(const Position& pos, const Position& dir, u8 layer, const ProjectileDef* def,
                                    u8 team)
    : SideScrollingCreature(team, def->sprite, pos.x, pos.y, layer, 0, 0x100, 0, 0xffff),
      dir_(dir),
      speed_(def->speed + Jitter(def->speedJitter)),
      launchSpeed_(def->launchSpeed),
      accel_(def->accel + Jitter(def->accelJitter)),
      explodeOnHit_(def->explodeOnHit),
      explodeWhenAnimDone_(def->explodeWhenAnimDone),
      pattern_(u8(def->pattern)),
      damage_(def->damage),
      passThrough_(def->passThrough),
      rank_(def->rank),
      killOffScreen_(def->killOffScreen),
      def_(def) {
    activeAttacker_ = &damageAttacker_;
    homing_.Set(0, 0, 0);
    lifetime_.Set(0, 0, 0);
    SetUpMotion();
    lifetime_.remaining.SetFrames(u32(def_->lifetime * 60) >> 8);
    if (dir_.x < 0) sprite_->oam()->flags |= Sprite::kFlipped;
    launchSound_ = nullptr;  // 0x0800b998: the launch sound, removed from this build
    if (!passThrough_ && TileAt(pos) != 0) {
        Explode();  // made inside a wall
    } else if (pattern_ == kProjectileHoming) {
        sm_.Start(this, kHomingState);
    } else if (pattern_ == kProjectileFlipRotate) {
        sm_.Start(this, kFlipRotateState);
    } else {
        sm_.Start(this, kMovingState);
    }
}

Entity::Position Projectile::AimAtPlayer() const {
    const Position p = gPlayerInterface->GetPosition();
    SideScrollingCreature* player = static_cast<SideScrollingCreature*>(gPlayerInterface->Self());
    return {p.x - sprite_->x(), p.y - sprite_->y() - (player->body()->height << 8)};
}

void Projectile::SetUpMotion() {
    if (passThrough_) body_->flags |= Body::kGhost;
    else body_->flags &= ~Body::kGhost;
    body_->flags &= ~Body::kHitsBodies;
    accelStep_ = {accel_, accel_};
    vel_ = Scale(dir_, launchSpeed_);
    flags_9b_ &= ~1;  // no gravity: the velocity does it all
    switch (pattern_) {
    case 0: case 6: case 7: case 9: case 10:
        targetVel_ = {0, 0};
        break;
    case kProjectileStraight:
    case kProjectileStraight3:
        targetVel_ = Scale(dir_, speed_);
        break;
    case kProjectileLob: {
        accelStep_ = {accel_, 0x4c};  // and it falls
        Position d = AimAtPlayer();
        if (d.y > 0) d.y = 0;
        if (d.x > sLobMaxX) d.x = sLobMaxX;
        if (d.x < -sLobMaxX) d.x = -sLobMaxX;
        // Throw harder the further (and higher) George is.
        const Fixed power = FixMul(d.x, d.x < 0 ? -sLobFactor : sLobFactor) - FixMul(d.y, sLobFactor);
        vel_ = Scale(dir_, power);
        targetVel_ = {FixMul(dir_.x, speed_), 0x300};
        break;
    }
    case kProjectileHoming:
    case kProjectileAimed: {
        Position d = AimAtPlayer();
        NormalizeVector(&d);
        targetVel_ = Scale(d, speed_);
        break;
    }
    case kProjectileFixed:
        break;
    case kProjectileFall: {
        // From rest, with the acceleration that reaches George at full speed:
        // v = sqrt(2 a s).
        Position d = AimAtPlayer();
        const Fixed twice = FixMul(0x200, VectorLength(&d));
        const Fixed accel = (twice << 4) / 0x4c90;
        const Fixed top = Fixed(IntSqrt(u32(FixMul(twice, accel))));
        NormalizeVector(&d);
        NormalizeVector(&d);
        accelStep_ = {accel, accel};
        targetVel_ = Scale(d, top);
        vel_ = {0, 0};
        break;
    }
    default:
        break;
    }
}

void Projectile::StepPhysics() {
    if (!loopStarted_ && !IsSoundPlaying(launchSound_)) {
        loopSound_ = nullptr;  // 0x0800b99c: the flight sound, removed from this build
        loopStarted_ = true;
    }
    sm_.Update(this);
    vel_.x = Approach(vel_.x, targetVel_.x, accelStep_.x);
    vel_.y = Approach(vel_.y, targetVel_.y, accelStep_.y);
    body_->vx = s16(vel_.x);
    body_->vy = s16(vel_.y);
    KillIfOffScreen();
    if (lifetime_.remaining.TotalFrames() == 0 && !sm_.Is(kExplodingState)) sm_.Change(this, kExplodingState);
    lifetime_.remaining.Tick();
    SideScrollingCreature::StepPhysics();
}

Entity::Position Projectile::vf23() const {
    // Sprite 0x18 always pushes up and away; the others along their direction.
    Position v = dir_;
    if (sprite_->oam()->resource == 0x18) v = {dir_.x < 0 ? -0x100 : 0x100, -0x100};
    v = Scale(v, damage_);
    return {FixMul(v.x, 0x19), FixMul(v.y, 0x19)};
}

void Projectile::OnTouch(HitBox*, SideScrollingCreature* other, HitBox*) {
    if ((other->team() == 2 || team_ != other->team()) && explodeOnHit_ && !(other->creatureFlags() & 4) &&
        !(other->health().flags & 2)) {
        // Of two projectiles the one of lower rank goes on.
        auto* p = static_cast<Projectile*>(other->Cast(GetTypeId()));
        if (p && p->rank() < rank_) return;
        Explode();
    }
}

// ------------------------------------------------------------------ states

void Projectile::MovingState_Enter() {
    if (pattern_ == kProjectileFall) StartTrail(4, 0x8000);
    sprite_->RestartAnimation(1);
}

void Projectile::MovingState_Update() {
    if (HitSomething() && explodeOnHit_) Explode();
    else if (AnimationDone() && explodeWhenAnimDone_) Explode();
}

void Projectile::MovingState_Exit() {
    if (pattern_ == kProjectileFall) StopTrail();
    StopSound(&loopSound_);
}

void Projectile::HomingState_Update() {
    if (HitSomething() && explodeOnHit_) {
        Explode();
        return;
    }
    if (AnimationDone() && explodeWhenAnimDone_) Kill();  // (and carries on)
    if (homing_.remaining.TotalFrames() == 0) {
        sm_.Change(this, kMovingState);
        return;
    }
    Position d = AimAtPlayer();
    NormalizeVector(&d);
    targetVel_ = Scale(d, speed_);
    homing_.remaining.Tick();
}

void Projectile::FlipRotateState_Update() {
    SpriteOam* oam = sprite_->oam();
    const u8 flags = oam->flags;
    if (flags & Sprite::kFinished) {
        // At each end, mirror the sprite and toggle control bit 3 (kStopped;
        // with the frame check below it makes the spin play back: inferred).
        oam->flags = u8((flags & ~Sprite::kFlipped) | ((flags ^ 1) & 1));
        if (!(oam->control & Sprite::kStopped)) {
            oam->flags &= ~Sprite::kFinished;
            oam->control |= Sprite::kStopped;
        } else {
            oam->control &= ~Sprite::kStopped;
        }
    }
    if (!(oam->control & Sprite::kStopped) && sprite_->Frame() == (sprite_->FrameCount() >> 1) - 1) Kill();
}

void Projectile::ExplodingState_Enter() {
    vel_ = {0, 0};
    targetVel_ = {0, 0};
    flags_9b_ &= ~0x80;  // no body box from the frames
    if (pattern_ == kProjectileLob) {
        // A different landing animation when there is ground just below.
        const Position below = {body_->x + (body_->width << 7), body_->y + (body_->height << 8) + 0x700};
        sprite_->RestartAnimation(TileAt(below) != 0 ? 3 : 2);
    } else if (pattern_ < 6 || pattern_ > 7) {
        if (sprite_->AnimationCount() <= 2) Kill();  // nothing to show
        else sprite_->RestartAnimation(2);
    }
    // 0x0800b9a0(resource): the explosion sound, removed from this build.
}

}  // namespace game
