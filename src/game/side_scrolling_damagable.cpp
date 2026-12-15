// SideScrollingBasicDamagable, hand-converted from the ROM.
#include "game/side_scrolling_damagable.hpp"

namespace game {

const char* const SideScrollingBasicDamagable::kTypeName = "SideScrollingBasicDamagable";

using Damagable = SideScrollingBasicDamagable;
const Damagable::SM::State Damagable::kIdleState = {
    &Damagable::IdleState_Enter, &Damagable::IdleState_Update, &Damagable::IdleState_Exit, "IdleState"};
const Damagable::SM::State Damagable::kIdleGalactusState = {
    &Damagable::IdleGalactusState_Enter, &Damagable::IdleGalactusState_Update,
    &Damagable::IdleGalactusState_Exit, "IdleGalactusState"};
const Damagable::SM::State Damagable::kInactiveState = {
    &Damagable::InactiveState_Enter, &Damagable::InactiveState_Update, &Damagable::InactiveState_Exit,
    "InactiveState"};
const Damagable::SM::State Damagable::kBreakingState = {
    &Damagable::BreakingState_Enter, &Damagable::BreakingState_Update, &Damagable::BreakingState_Exit,
    "BreakingState"};
const Damagable::SM::State Damagable::kDamageState = {
    &Damagable::DamageState_Enter, &Damagable::DamageState_Update, &Damagable::DamageState_Exit, "DamageState"};
const Damagable::SM::State Damagable::kDestroyedState = {
    &Damagable::DestroyedState_Enter, &Damagable::DestroyedState_Update, &Damagable::DestroyedState_Exit,
    "DestroyedState"};

namespace {
constexpr u32 kGalactusTurnFrames = 600;  // 10 seconds
}

Entity* Damagable::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Damagable, 0x128>())) Damagable(Fixed(x), Fixed(y), u8(layer), reinterpret_cast<u32*>(savedState),
                                            type, def);
}

Damagable::SideScrollingBasicDamagable(Fixed x, Fixed y, u8 layer, u32* savedState, u16 type,
                                       const PlacedObjectDef* def)
    : SideScrollingCreature(2, def->sprite, x, y, layer, u32(reinterpret_cast<uintptr_t>(savedState)),
                            s32(*savedState), 0, type),
      def_(static_cast<const BasicDamagableDef*>(def)) {
    timer_.Set(0, 0, 0);
    stages_ = u8(sprite_->AnimationCount() - 3);
    idleAnim_ = u8(stages_ + 2);  // the last animation
    if (def_->flag40) sprite_->oam()->flags |= Sprite::kFlag40;
    if (def_->flipped) sprite_->oam()->flags |= Sprite::kFlipped;
    if (health_.hp != 0) {
        breakOnTouch_ = def_->breakOnTouch;
        flags_9b_ = u8((flags_9b_ & ~0x42) | (def_->canBeHurt & 1) << 1 | (def_->solid & 1) << 6);
        sm_.Start(this, galactus_ ? kIdleGalactusState : kIdleState);
    } else {
        breakOnTouch_ = 0;
        flags_9b_ &= ~2;
        sm_.Start(this, kDestroyedState);
    }
    flags_9b_ &= ~1;  // no gravity
    if (def_->spriteLayer >= 0) sprite_->oam()->layer = u8(def_->spriteLayer);
    if (def_->spritePriority >= 0) sprite_->oam()->priority = u8(def_->spritePriority);
}

void Damagable::StepPhysics() {
    body_->vx = 0;
    body_->vy = 0;
    sm_.Update(this);
    if (meter_) meter_->Update();
    timer_.remaining.Tick();
    SideScrollingCreature::StepPhysics();
}

void Damagable::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgDestroyA) {
        sm_.Change(this, kBreakingState);
        ZeroHealth();
    } else if (msg == kMsgDestroyB) {
        Destroy();
    }
}

void Damagable::OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) {
    if (breakOnTouch_) SideScrollingCreature::TakeDamage(health_.hp);  // all of it
    if (meter_) meter_->SetValue(health_.hp);
    SideScrollingCreature::OnTouch(mine, other, theirs);
}

void Damagable::TakeDamage(s32 amount) {
    if (!(flags_9b_ & 2) || health_.hp <= 0) return;
    if (amount < health_.hp) {
        health_.hp -= amount;
        if (health_.hp > health_.max) health_.hp = health_.max;
        if (health_.hp > 0) health_.flags &= ~1;
        OnHurt();
    } else {
        ZeroHealth();
        OnDeath();
    }
}

// Show the damage stage for the hit points left: 0 nearly whole .. stages-1.
void Damagable::OnHurt() {
    const Fixed left = (health_.hp << 4) / (health_.max >> 4);  // fraction of full, 24.8
    const s32 shown = FixMul(left, stages_ << 8) >> 8;
    stage_ = u8(stages_ - shown);
    if (stage_ == stages_) --stage_;
    sm_.Change(this, kDamageState);
    if (meter_) meter_->SetValue(health_.hp);
}

void Damagable::OnDeath() {
    sm_.Change(this, kBreakingState);  // (the ROM skips the old state's exit; all are empty)
    if (meter_) {
        meter_->SetValue(0);
        meter_->Disappear();
    }
}

void Damagable::BreakingState_Update() {
    if (AnimationDone()) {
        SendMessageToTargets(&def_->onBroken, this, kMsgTrigger);
        sm_.Change(this, kDestroyedState);
    }
}

void Damagable::DamageState_Update() {
    if (!galactus_) {
        // Back to idle only from the lightest stage; heavier ones keep showing.
        if (stage_ == 0 && AnimationDone()) sm_.Change(this, kIdleState);
    } else if (timer_.remaining.TotalFrames() == 0) {
        sm_.Change(this, kInactiveState);
    } else if (AnimationDone()) {
        sm_.Change(this, kIdleGalactusState);
    }
}

void Damagable::IdleGalactusState_Enter() {
    sprite_->SetAnimation(idleAnim_);
    body_->flags |= Body::kHitsBodies | Body::kSolid;
    body_->flags &= ~Body::kGhost;
    flags_9b_ |= 2;  // can be hurt
}

void Damagable::IdleGalactusState_Update() {
    if (timer_.remaining.TotalFrames() == 0) {
        timer_.remaining.SetFrames(kGalactusTurnFrames);
        sm_.Change(this, kInactiveState);
    }
}

void Damagable::InactiveState_Enter() {
    sprite_->SetAnimation(u8(idleAnim_ + 1));
    body_->flags &= ~(Body::kHitsBodies | Body::kSolid);
    body_->flags |= Body::kGhost;
    flags_9b_ &= ~2;
}

void Damagable::InactiveState_Update() {
    if (timer_.remaining.TotalFrames() == 0) {
        timer_.remaining.SetFrames(kGalactusTurnFrames);
        sm_.Change(this, kIdleGalactusState);
    }
}

}  // namespace game
