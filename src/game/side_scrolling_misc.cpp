// Small side-scrolling objects, hand-converted from the ROM.
#include "game/side_scrolling_misc.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"

namespace game {

const char* const SideScrollingRespawnPoint::kTypeName = "SideScrollingRespawnPoint";
const char* const SideScrollingParticleEffect::kTypeName = "SideScrollingParticleEffect";
const char* const SideScrollingFloatingBubble::kTypeName = "SideScrollingFloatingBubble";

// ------------------------------------------------------------ SideScrollingEndLevel

Entity* SideScrollingEndLevel::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type,
                                      const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<SideScrollingEndLevel, 0xe0>())) SideScrollingEndLevel(Fixed(x), Fixed(y), u8(layer),
                                                       reinterpret_cast<u8*>(savedState), type, def);
}

SideScrollingEndLevel::SideScrollingEndLevel(Fixed x, Fixed y, u8 layer, u8* reached, u16 type,
                                             const PlacedObjectDef* def)
    // The saved-state pointer also lands in the base's unused argument.
    : SideScrollingCreature(0, 0x17, x, y, layer, u32(reinterpret_cast<uintptr_t>(reached)), 0, 0, type),
      reached_(reached), def_(static_cast<const EndLevelDef*>(def)) {
    sprite_->oam()->priority = 0x1e;
    flags_9b_ &= ~1;  // no gravity
}

void SideScrollingEndLevel::OnTouch(HitBox*, SideScrollingCreature* other, HitBox*) {
    if (other && other->Cast(SideScrollingPlayer::GetTypeId()) && *reached_ == 0) {
        *reached_ = 1;
        SendMessageToTargets(&def_->onReached, this, kMsgTrigger);
    }
}

// ------------------------------------------------------------ SideScrollingRespawnPoint

using RespawnPoint = SideScrollingRespawnPoint;
const RespawnPoint::SM::State RespawnPoint::kIdleState = {
    &RespawnPoint::IdleState_Enter, &RespawnPoint::IdleState_Update, &RespawnPoint::IdleState_Exit,
    "IdleState"};
const RespawnPoint::SM::State RespawnPoint::kTriggeredState = {
    &RespawnPoint::TriggeredState_Enter, &RespawnPoint::TriggeredState_Update,
    &RespawnPoint::TriggeredState_Exit, "TriggeredState"};
const RespawnPoint::SM::State RespawnPoint::kActiveState = {
    &RespawnPoint::ActiveState_Enter, &RespawnPoint::ActiveState_Update, &RespawnPoint::ActiveState_Exit,
    "ActiveState"};
const RespawnPoint::SM::State RespawnPoint::kRespawnState = {
    &RespawnPoint::RespawnState_Enter, &RespawnPoint::RespawnState_Update,
    &RespawnPoint::RespawnState_Exit, "RespawnState"};

Entity* RespawnPoint::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<RespawnPoint, 0x118>())) RespawnPoint(Fixed(x), Fixed(y), u8(layer),
                                               reinterpret_cast<u8*>(savedState), type, def);
}

RespawnPoint::SideScrollingRespawnPoint(Fixed x, Fixed y, u8 layer, u8* reached, u16 type,
                                        const PlacedObjectDef* def)
    : SideScrollingCreature(0, 0x56, x, y, layer, u32(reinterpret_cast<uintptr_t>(reached)), 0, 0, type),
      reached_(reached), def_(static_cast<const RespawnPointDef*>(def)) {
    sprite_->oam()->priority = 0x1e;
    flags_9b_ &= ~1;  // no gravity

    // George is (re)starting here: within 32 pixels of the spot.
    const Position player = gPlayerInterface->GetPosition();
    const Position spot = RespawnSpot();
    const Position d = {player.x - spot.x, player.y - spot.y};
    if (VectorLengthSquared(&d) < ToFixed(32 * 32)) {
        sm_.Start(this, kRespawnState);
    } else if (*reached_ != 0 || gPlayerInterface->RespawnPosition().x > GetX()) {
        // Reached before, or George's respawn point is already further on.
        sm_.Start(this, kActiveState);
    } else {
        sm_.Start(this, kIdleState);
    }
    if (Save()->field90() == 4) sprite_->SetHidden(true);
}

void RespawnPoint::OnTouch(HitBox*, SideScrollingCreature* other, HitBox*) {
    if (other && other->Cast(SideScrollingPlayer::GetTypeId())) touched_ = 1;
}

void RespawnPoint::Update() {
    // HUD mode 4: no checkpoints. (The update below still runs this frame.)
    if (Save()->field90() == 4) Destroy();
    sm_.Update(this);
    SideScrollingCreature::Update();
    touched_ = 0;
}

void RespawnPoint::IdleState_Update() {
    if (touched_) sm_.Change(this, kTriggeredState);
}

void RespawnPoint::TriggeredState_Enter() {
    sprite_->SetAnimation(3);
    PlaySound(0x19, -1);
    *reached_ = 1;
    SendMessageToTargets(&def_->onReached, this, kMsgTrigger);
    if (!CurrentLevelFlag0()) {
        Save()->MarkCheckpoint();
        gPlayer->respawn_ = RespawnSpot();
        SetLevelStartFlag(1);
    }
}

void RespawnPoint::TriggeredState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) sm_.Change(this, kActiveState);
}

void RespawnPoint::RespawnState_Enter() {
    *reached_ = 1;
    sprite_->SetAnimation(2);
    sentRespawned_ = 0;
}

void RespawnPoint::RespawnState_Update() {
    if (!sentRespawned_) {
        SendMessageToTargets(&def_->onRespawned, this, kMsgTrigger);
        sentRespawned_ = 1;
    }
    if (sprite_->oam()->flags & Sprite::kFinished) sm_.Change(this, kActiveState);
}

// ------------------------------------------------------------ SideScrollingParticleEffect

SideScrollingParticleEffect::SideScrollingParticleEffect(u16 resource, Fixed x, Fixed y, u8 layer,
                                                         u8 animation)
    : SideScrollingObject(resource, x, y, layer, 0, 0xffff) {
    sprite_->SelectAnimation(animation);
    sprite_->oam()->control &= ~Sprite::kStopped;
    sprite_->SetHidden(false);
}

// ------------------------------------------------------------ SideScrollingFloatingBubble

SideScrollingFloatingBubble::SideScrollingFloatingBubble(Fixed x, Fixed y, u8 layer)
    : SideScrollingCreature(0, 0x1a, x, y, layer, 0, 0x100, 0, 0) {
    flags_9b_ &= ~1;  // no gravity: it sets its own speed
    sprite_->SetAnimation(0);
    sprite_->oam()->layer = 0;
}

void SideScrollingFloatingBubble::StepPhysics() {
    body_->vy = kRiseSpeed;
    SideScrollingCreature::StepPhysics();
    if (sprite_->y() < kPopHeight) Destroy();
}

}  // namespace game
