// SideScrollingPlayer: the PlayerInterface commands (cutscenes, camera
// locks, level and minigame starts), hurting and dying, the HUD, sprite
// frame events and the effects they spawn. Hand-converted from the ROM.
#include "game/side_scrolling_misc.hpp"  // SideScrollingFloatingBubble
#include "game/world_map.hpp"            // EffectPool
#include "side_scrolling_player_internal.hpp"

namespace game {

// ------------------------------------------------------------------ cutscene commands
void Player::EnterCutsceneMode() {
    LockInput(true);
    Notify([](PlayerObserver* o) { o->OnEvent09(); });
}

void Player::ExitCutsceneMode() {
    LockInput(false);
    ChangeState(kExitCutsceneModeState);
}

void Player::StartLevelIntro() {
    LockInput(true);
    ChangeState(kLevelStartState);
}

void Player::StartLevelEnd() {
    LockInput(true);
    ChangeState(kLevelEndState);
}

void Player::StartGameEnd() {
    LockInput(true);
    ChangeState(kGameEndState);
}

// Walk him (input locked) to target.x; Update drops the autopilot when he
// arrives.
void Player::SetAutopilot(const Entity::Position& target) {
    LockInput(true);
    autopilot_ = new PlayerAutopilot;
    autopilot_->Set(this, target.x);
}

void Player::StandAt(const Entity::Position& target) {
    SetAutopilot(target);
    ChangeState(kStandState);
}

void Player::Freeze() { ChangeState(kFreezeState); }

void Player::SetBodyFlag() { body_->flags |= Body::kHitsBodies; }
void Player::ClearBodyFlag() { body_->flags &= ~Body::kHitsBodies; }

// ------------------------------------------------------------------ camera
// The camera point, once set, holds the camera until ReleaseCamera.
void Player::ReleaseCamera() {
    if (!(flags118_ & kCameraPointSet)) return;
    flags118_ &= ~kCameraPointSet;
    LockInput(false);
}

void Player::LockCameraHere() {
    if (flags118_ & kCameraPointSet) return;
    flags118_ |= kCameraPointSet;
    cameraPoint_ = focus_->pos;
    gCamera->SnapTo(cameraPoint_);
}

void Player::LockCameraAt(Fixed x, Fixed y) {
    if (flags118_ & kCameraPointSet) return;
    flags118_ |= kCameraPointSet;
    cameraPoint_ = {x, y};
    gCamera->SnapTo(cameraPoint_);
    Notify([](PlayerObserver* o) { o->OnEvent08(); });
}

// Like LockCameraAt, but the camera pans there (mode 8) with input locked.
void Player::MoveCameraTo(Fixed x, Fixed y) {
    if (flags118_ & kCameraPointSet) return;
    LockInput(true);
    flags118_ |= kCameraPointSet;
    cameraPoint_ = {x, y};
    SetCameraMode(8);
    Notify([](PlayerObserver* o) { o->OnEvent08(); });
}

// ------------------------------------------------------------------ level and minigame starts
void Player::StartRocket() { ChangeState(kRocketState); }
void Player::StartBubble() { ChangeState(kBubbleState); }
void Player::StartBalloonMinigame() { ChangeState(kBalloonMinigameState); }

// The rising (timed) levels: camera mode 7, the minigame HUD and its clock.
void Player::Command31() {
    SetCameraMode(7);
    Save()->set_field90(4);
    Save()->StartTimer();
    Notify([](PlayerObserver* o) { o->OnEvent16(); });
    Notify([](PlayerObserver* o) { o->OnEvent14(); });
}

// Kind 0 dances (LevelCompleteState); kinds 1 and 2 tell the level at once.
// Nothing happens once his hit boxes are off (he is dying).
void Player::CompleteLevel(u8 kind) {
    const u8 before = flags118_;
    flags118_ |= kLevelDone;
    if (flags_9b_ & 4) return;
    if (before & kBonusEnd) kind = 2;
    if (kind == 0) ChangeState(kLevelCompleteState);
    else if (kind <= 2) Notify([](PlayerObserver* o) { o->OnEvent07(); });
}

void Player::ShowHud() {
    Notify([](PlayerObserver* o) { o->OnEvent13(); });
    if (Save()->field90() == 4) return;
    Notify([](PlayerObserver* o) { o->OnEvent15(); });
    Notify([](PlayerObserver* o) { o->OnEvent14(); });
}

// ------------------------------------------------------------------ health
void Player::AddHealth(s32 amount) {
    health_.hp += amount;
    if (health_.hp > health_.max) health_.hp = health_.max;
    if (health_.hp > 0) health_.flags &= ~1;
    const s32 hp = Health();
    Notify([hp](PlayerObserver* o) { o->OnEvent00(u32(hp)); });
}

// Only while he can be hurt (creature flag bit 1), except that a big hit
// (over 4 points) gets through the flashing too, unless he is dying or the
// invulnerability cheat is on.
void Player::Hurt(s32 damage, bool hitEffect) {
    bool hurtable = (flags_9b_ & 2) != 0;
    if (damage > 0x400 && !(flags_9b_ & 4) && !Save()->invulnerable()) hurtable = true;
    if (!hurtable || Health() <= 0) return;
    PlayGameSound(Is(kRocketState) ? 0x10 : 7);
    if (hitEffect) SpawnHitEffect();
    if (damage < Health()) {
        if (!Save()->noDamage()) {
            health_.hp -= damage;
            if (health_.hp > health_.max) health_.hp = health_.max;
            if (health_.hp > 0) health_.flags &= ~1;
        }
        OnHurt();
    } else {
        OnDeath();
    }
}

// Flash for a while (the tuning's count x 8 frames) without taking hits.
void Player::OnHurt() {
    flags_9b_ &= ~2;
    flags119_ |= kSavedHurtable;
    flash_ = (flash_ & 7) | u32(tuning_->hurtFlashFrames) << 3;
    flash_ &= ~4;
    const s32 hp = Health();
    Notify([hp](PlayerObserver* o) { o->OnEvent00(u32(hp)); });
}

// Out of hit points: no more hit boxes, and (unless the invulnerability
// cheat is on) Update starts the death next frame. The clock stops ticking.
void Player::OnDeath() {
    health_.hp = 0;
    if (health_.max < 0) health_.hp = health_.max;
    if (health_.hp > 0) health_.flags &= ~1;
    flags_9b_ |= 4;
    flags118_ = u8((flags118_ & ~kDying) | (Save()->invulnerable() ? 0 : kDying));
    const s32 hp = Health();
    Notify([hp](PlayerObserver* o) { o->OnEvent00(u32(hp)); });
    if (flags11a_ & kTicking) {
        flags11a_ &= ~kTicking;
        StopSound(&tickSound_);
    }
}

// ------------------------------------------------------------------ frame events
// Points marked on his animation frames: 1 shakes the camera, 2 blows a
// floating bubble, 7 kicks up dust (a ring on the water when swimming),
// 8 breathes bubbles, 20 starts an animation's sound.
void Player::OnFrameEvent(const SpritePoint* ev) {
    // The point, mirrored when the sprite is flipped.
    auto at = [this, ev]() -> Position {
        const Fixed dx = (sprite_->oam()->flags & Sprite::kFlipped) ? -(ev->x << 8) : ev->x << 8;
        return {sprite_->x() + dx, sprite_->y() + (ev->y << 8)};
    };
    switch (ev->type) {
    case 1:
        if (gCamera->shakeFrames < 25) gCamera->shakeFrames = 25;
        gCamera->shake = 0x800;
        break;
    case 2: {
        const Position p = at();
        new (PoolAlloc(sizeof(SideScrollingFloatingBubble)))
            SideScrollingFloatingBubble(p.x, p.y, sprite_->oam()->layer);
        break;
    }
    case 7: {
        const Position p = at();
        if (flags118_ & kSwimming) SpawnWaterRing(p.x, p.y);
        else SpawnDust(p.x, p.y);
        break;
    }
    case 8: {
        const Position p = at();
        SpawnBubbles(p.x, p.y);
        break;
    }
    case 20:
        PlayAnimationSound(sprite_->oam()->resource, s8(sprite_->oam()->animation));
        break;
    }
    SideScrollingCreature::OnFrameEvent(ev);
}

// ------------------------------------------------------------------ effects
namespace {
// The fields every player effect fills the same way.
EffectDesc PlayerEffect(u32 resource, const SpriteOam* oam, s32 priorityDelta, Fixed x, Fixed y) {
    EffectDesc d = {};
    d.resource = resource;
    d.layerIndex = oam->layerIndex;
    d.priority = u32(oam->priority + priorityDelta);
    d.x = x;
    d.y = y;
    d.drag = 0x100;
    d.endWithAnimation = 1;
    return d;
}
}  // namespace

// A splash on the water line (his y rounded up to a whole tile); high:
// 8 pixels further up, as he dives in.
void Player::SpawnSplash(bool high) {
    Fixed y = ((((sprite_->y() >> 8) - 1) | 7) + 1) << 8;
    if (high) y -= 0x800;
    EffectDesc d = PlayerEffect(0x1f, sprite_->oam(), 1, sprite_->x(), y);
    d.layer = sprite_->oam()->layer;
    gEffects->Spawn(d);
}

// A puff that drifts off at a random angle; only on platform tiles.
void Player::SpawnDust(Fixed x, Fixed y) {
    if (!OnPlatformTile()) return;
    EffectDesc d = PlayerEffect(0x1c, sprite_->oam(), -1, x, y);
    d.vx = (Random::Instance()->Range(0, 63) << 2) - 0x80;
    d.vy = (Random::Instance()->Range(0, 63) << 2) + 0x80;
    d.drag = 0xfd;
    d.gravity = 1;
    gEffects->Spawn(d);
}

void Player::SpawnHitEffect() {
    EffectDesc d = PlayerEffect(0x21, sprite_->oam(), -1, sprite_->x(), sprite_->y());
    d.layer = sprite_->oam()->layer;
    gEffects->Spawn(d);
}

void Player::SpawnBubbles(Fixed x, Fixed y) {
    EffectDesc d = PlayerEffect(0x1e, sprite_->oam(), 1, x, y);
    d.layer = sprite_->oam()->layer;
    d.drag = 0x4c;
    d.flag40 = 1;
    gEffects->Spawn(d);
}

// A ring rising to the surface; only under water.
void Player::SpawnWaterRing(Fixed x, Fixed y) {
    const s32 depth = WaterDepthAt(x, y);
    if (depth == 0) return;
    EffectDesc d = PlayerEffect(0x20, sprite_->oam(), -1, x, y);
    d.endWithAnimation = 0;
    d.vy = -0x200;
    d.lifetime = u32(depth);
    gEffects->Spawn(d);
}

}  // namespace game
