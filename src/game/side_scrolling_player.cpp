// SideScrollingPlayer (George): construction, the frame update and the
// helpers the states share. Hand-converted from the ROM. The states are in
// side_scrolling_player_states*.cpp.
#include "game/side_scrolling_player.hpp"
#include "side_scrolling_player_internal.hpp"
#include "game/side_scrolling_pickup.hpp"
#include "game/display.hpp"
#include "game/triggers.hpp"
#include "game/world_map.hpp"  // EffectPool

namespace game {

const char* const SideScrollingPlayer::kTypeName = "SideScrollingPlayer";


#define GAME_DEFINE_PLAYER_STATE(N)                                                       \
    const Player::SM::State Player::k##N##State = {&Player::N##State_Enter,              \
                                                  &Player::N##State_Update,             \
                                                  &Player::N##State_Exit, #N "State"};
GAME_PLAYER_STATES(GAME_DEFINE_PLAYER_STATE)
#undef GAME_DEFINE_PLAYER_STATE

namespace {
constexpr u32 kTuningId = 0x76;     // level-data template with the player's settings
constexpr u16 kPlayerSprite = 0x55;
}  // namespace

// Body boxes for kinds 1-4 (0x0300008c, 0x0300007c, 0x0300006c, 0x0300005c,
// set by the static constructor at 0x08048720); kind 0 is the box from the
// animation frames. Pixels from the sprite origin.
const Player::Box Player::kBodyBoxes[4] = {
    {-12, -14, 25, 18},  // 1 swimming
    {-14, -14, 29, 14},  // 2 crawling
    {-4, -16, 8, 16},    // 3 small (inferred: in a bubble)
    {-6, -48, 12, 46},   // 4 hanging
};

// ------------------------------------------------------------------ jump component
const PlayerJump::SM::State PlayerJump::kOnGroundState = {
    &PlayerJump::OnGroundState_Enter, &PlayerJump::OnGroundState_Update, &PlayerJump::OnGroundState_Exit,
    "OnGroundState"};
const PlayerJump::SM::State PlayerJump::kJumpState = {
    &PlayerJump::JumpState_Enter, &PlayerJump::JumpState_Update, &PlayerJump::JumpState_Exit, "JumpState"};
const PlayerJump::SM::State PlayerJump::kFallState = {
    &PlayerJump::FallState_Enter, &PlayerJump::FallState_Update, &PlayerJump::FallState_Exit, "FallState"};

PlayerJump::PlayerJump(SideScrollingPlayer* player, Fixed jumpSpeed) : player_(player), jumpSpeed_(jumpSpeed) {
    player_->gravity_ = player_->tuning_->gravity;
    sm_.Start(this, kOnGroundState);
}

void PlayerJump::Update() {
    sm_.Update(this);
    // Look ahead of the fall: the camera aims lower while he drops.
    if (!grounded_ && player_->body_->vy >= 1) player_->SetCameraOffsetY(0x6400, 0x800);
    else player_->SetCameraOffsetY(-0x2800, 0x800);
}

void PlayerJump::JumpState_Enter() {
    gPhysics->MoveBody(player_->body_, 0, s16(0xfc00), false);  // lift off the ground
    player_->gravity_ = player_->tuning_->gravity;
    boostFrames_ = 2;
    player_->PlayAction(0x1c, true);
    player_->body_->vy = s16(jumpSpeed_);
    grounded_ = false;
    unused3e_ = false;
    airFrames_ = 0;
}

void PlayerJump::JumpState_Update() {
    if (boostFrames_ > 0) --boostFrames_;
    hitCeiling_ = player_->body_->carryVy != 0;  // carried up or down by a moving body
    if (player_->OnGroundNow() || hitCeiling_) {
        sm_.Change(this, kOnGroundState);
    } else if (boostFrames_ != 0) {
        player_->body_->vy = s16(jumpSpeed_);  // full speed for the first frames
    } else if (player_->sprite_->oam()->flags & Sprite::kFinished) {
        sm_.Change(this, kFallState);
    }
}

void PlayerJump::FallState_Enter() {
    player_->PlayAction(0x1d, true);
    airFrames_ = 0;
    grounded_ = false;
}

void PlayerJump::FallState_Update() {
    ++airFrames_;
    if (player_->OnGroundNow()) sm_.Change(this, kOnGroundState);
}

// ------------------------------------------------------------------ autopilot
bool PlayerAutopilot::Arrived() const {
    Fixed d = player->sprite()->x() - targetX;
    if (d < 0) d = -d;
    return d < 0x300;
}

bool PlayerAutopilot::RightHeld() const {
    const Fixed x = player->sprite()->x();
    return x < targetX - 0x300 || (x < targetX && player->body()->vx <= 0);
}

bool PlayerAutopilot::LeftHeld() const {
    const Fixed x = player->sprite()->x();
    return x > targetX + 0x300 || (x > targetX && player->body()->vx >= 0);
}

// ------------------------------------------------------------------ construction
Player::SideScrollingPlayer(Fixed x, Fixed y, u8 layer, bool startInCutscene, bool faceRight)
    : SideScrollingCreature(0, kPlayerSprite, x, y, layer, 0,
                            s32(static_cast<const PlayerTuning*>(FindLevelData(kTuningId))->maxHealth) << 8, 0,
                            0xffff),
      tuning_(static_cast<const PlayerTuning*>(FindLevelData(kTuningId))) {
    gPlayer = this;
    activeAttacker_ = &touchAttacker_;
    flags_ |= kFlagActive;
    if (!faceRight) {
        facingLeft_ = true;
        sprite_->oam()->flags |= Sprite::kFlipped;
    }
    CreateCamera();
    respawn_ = {Fixed(RespawnPixelX()) << 8, Fixed(RespawnPixelY()) << 8};
    Reset();
    jump_ = new PlayerJump(this, -tuning_->jumpSpeed);
    sm_.Start(this, kLevelWaitStartState);

    focusOffset_->pos = focusOffset_->target;
    focus_->target = {sprite_->x() + focusOffset_->pos.x, sprite_->y() + focusOffset_->pos.y};
    focus_->pos = focus_->target;

    SnapToGround();
    sprite_->oam()->priority = 8;
    sprite_->SetFixedPosition(body_->x - bodyBox_.x * 0x100, body_->y - bodyBox_.y * 0x100);
    icon_ = new PlayerIcon;
    if (startInCutscene) EnterCutsceneMode();
}

Player::~SideScrollingPlayer() {
    delete jump_;
    delete focus_;
    delete focusOffset_;
    if (autopilot_) {
        delete autopilot_;
        autopilot_ = nullptr;
    }
    delete icon_;
    StopSound(&sound17c_);
    gPlayer = nullptr;
}

void Player::CreateCamera() {
    focusOffset_ = new Follower{};
    focusOffset_->accel = {0xa00, 0xa00};
    focus_ = new Follower{};
    focus_->pos = {sprite_->x(), sprite_->y()};
    focus_->maxSpeed = {0x300, 0x300};
    focus_->accel = {0xf00, 0xf00};
    SetCameraLeadX(0x3c00, 0x800);
    LookAhead();
    UpdateCamera();
    flags118_ &= ~kCameraPointSet;
    gCamera->Follow(this);
}

// Back to a fresh start (level start and respawn).
void Player::Reset() {
    body_->y = ((((body_->y >> 8) - 1) | 7) + 1) << 8;  // down to a multiple of 8 pixels
    body_->flags |= Body::kOnGround;
    bodyBoxKind_ = 0;
    SetBodyBox(0);  // (already kind 0: does nothing)
    body_->mass = 0x10000;
    sprite_->oam()->priority = 8;
    health_.max = s32(tuning_->maxHealth) << 8;
    health_.hp = MaxHealth();
    if (health_.hp > health_.max) health_.hp = health_.max;
    if (health_.hp > 0) health_.flags &= ~1;
    flags_9b_ &= ~4;
    flags118_ &= ~kSwimming;
    flags_9b_ |= 1;  // gravity
    flags118_ &= ~(kBit2 | kDying);
    flags119_ &= ~kNoWater;
    LockInput(false);
    flags118_ &= 0x1f;
    body_->flags |= Body::kHitsBodies;
    body_->flags |= Body::kSolid;
    body_->flags &= ~Body::kGhost;

    *focusOffset_ = Follower{};
    focusOffset_->accel = {0xa00, 0xa00};
    *focus_ = Follower{};
    focus_->pos = {sprite_->x(), sprite_->y()};
    focus_->maxSpeed = {0x300, 0x300};
    focus_->accel = {0xf00, 0xf00};
    SetCameraLeadX(0x3c00, 0x800);
    LookAhead();
    UpdateCamera();

    sprite_->SetHidden(false);
    gCamera->Follow(this);
    flash_ &= 7;
    SetFlag1(!Invincible());
    rope_ = nullptr;
    lastRope_ = nullptr;
    flags118_ &= ~kOnRope;
    ropeRegrabFrames_ = 0;
    barsRegrabFrames_ = 0;
    if (InWater()) EnterWater(false);
}

// ------------------------------------------------------------------ frame update
void Player::StepPhysics() {
    if (!(flags_9b_ & 4) && !(flags118_ & kOnRope) && !(flags118_ & kSwimming) && !(flags119_ & kNoWater) &&
        InWater()) {
        EnterWater(true);
    }
    CheckRopeGrab();
    if (ropeRegrabFrames_ > 0) --ropeRegrabFrames_;
    if (barsRegrabFrames_ > 0) --barsRegrabFrames_;
    CheckHazards();
    sm_.Update(this);
    SetFlip(!FacingRight());
    CheckAutopilot();
    if (flags119_ & (kClampX | kClampY)) ClampToLevel();
    SideScrollingCreature::StepPhysics();
    UpdateFlash();
    UpdateCamera();
    lastFrame_ = sprite_->Frame();
    ResolveSolids();
    icon_->Update();
    if (!(flags118_ & kOnRope)) rope_ = nullptr;

    if (!(flags_9b_ & 4)) {
        SaveData* save = Save();
        const u32 seconds = save->timerMinutes() * 60 + save->timerSeconds();
        if (save->field90() == 4) {
            // A timed level: ticking for the last ten seconds (not in levels
            // 15-18), and time up kills him unless he is in a bubble.
            if (!(flags11a_ & kTicking) && seconds == 10 &&
                !(save->currentLevel() > 14 && save->currentLevel() < 19) && !Is(kEndOfBonusLevelState)) {
                StopSong();
                flags11a_ |= kTicking;
                tickSound_ = PlayGameSound(0xd);
            }
            if (Save()->timerMinutes() * 60 + Save()->timerSeconds() == 0 && !Is(kEndOfBonusLevelState)) {
                if (Is(kBubbleState)) {
                    ChangeState(kEndOfBonusLevelState);
                } else {
                    PlayGameSound(0xe);
                    OnDeath();
                }
            }
        } else if (save->field90() == 3) {
            // A bonus level: when the time is up it ends.
            if (seconds == 0 && !Is(kEndOfBonusLevelState)) ChangeState(kEndOfBonusLevelState);
        }
        if (flags11a_ & kTicking) {
            const s32 t = s32(Save()->timerMinutes() * 60 + Save()->timerSeconds());
            const s32 pitch = s32(double(t * t) * 2.72 + 128.0);
            if (tickSound_) gMusicPlayer->SetEffectPitch(tickSound_, s16(pitch));
        }
        if (flags11a_ & kRising) {
            // A rising level: he dies if he drops 112 pixels below the camera's
            // point; the camera climbs faster when he is near the top.
            if (focus_->pos.y + 0x7000 < sprite_->y()) OnDeath();
            const BackgroundLayer* bg = gDisplay->map.layers[sprite_->oam()->layerIndex];
            const Fixed screenY = sprite_->y() - bg->ScrollY();
            focus_->maxSpeed = {0x300, screenY < 0x2000 ? (0x2100 - screenY) >> 4 : 0x4c};
        }
    }
    if (flags118_ & kDying) ChangeState(kDieInitialState);

    // Bananas owed (kind-2 pickups) are paid one every 9 frames.
    if (field124_ != 0 && ++payoutTimer_ > 8) {
        payoutTimer_ = 0;
        --field124_;
        SpawnPickup(body_->x, body_->y, 0, kPickupBanana, true);
    }
    if (KeyHeld(kKeySelect) || KeyHeld(kKeyL)) ShowHud();
    if (Save()->invulnerable() && KeyHeld(kKeyL)) RiseBy(0x500, 0x500);  // the cheat lets him fly
    flags119_ &= 0x3f;
    ClearPickupBusy();
}

void Player::SetFlip(bool flipped) {
    sprite_->oam()->flags = u8((sprite_->oam()->flags & ~Sprite::kFlipped) | (flipped ? Sprite::kFlipped : 0));
}

bool Player::Invincible() const {
    return flashFrames() != 0 || Save()->invulnerable() || (flash_ & 1);
}

void Player::UpdateFlash() {
    const bool before = Invincible();
    if (flashFrames() != 0) {
        const u32 left = flashFrames() - 1;
        flash_ = (flash_ & 7) | left << 3;
        // Two frames in the flash palette, two in his own.
        const bool normal = (left & 3) > 1;
        if (!normal) {
            if (flash_ & 2) sprite_->UsePaletteOf(flashPalette_);
        } else if (!(flash_ & 2)) {
            sprite_->UsePaletteOf(sprite_->oam()->resource);
        }
        flash_ = (flash_ & ~2u) | (normal ? 2 : 0);
        if (flashFrames() == 0) {
            if (!(flash_ & 2)) sprite_->UsePaletteOf(sprite_->oam()->resource);
            flash_ |= 2;
        }
    }
    const bool after = Invincible();
    if (after != before) {
        if (after) {  // keep "can be hurt" aside while invincible
            flags119_ = u8((flags119_ & ~kSavedHurtable) | ((flags_9b_ & 2) ? kSavedHurtable : 0));
            flags_9b_ &= ~2;
        } else {
            flags_9b_ = u8((flags_9b_ & ~2) | ((flags119_ & kSavedHurtable) ? 2 : 0));
        }
    }
}

void Player::SetFlag1(bool v) {
    if (Invincible()) flags119_ = u8((flags119_ & ~kSavedHurtable) | (v ? kSavedHurtable : 0));
    else flags_9b_ = u8((flags_9b_ & ~2) | (v ? 2 : 0));
}

bool Player::CanBeHurt() const {
    return !LevelTransitionActive() && !Invincible();
}

// The ROM passes the trigger its own arguments; OnCollision ignores them.
void Player::OnTouchTrigger(HitBox*, Entity* trigger, HitBox*) {  // 0x08043b34
    static_cast<TriggerBox*>(trigger)->OnCollision(this);
}

void Player::OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) {
    if (flags_9b_ & 4) return;
    if ((other->team() == 2 || team_ != other->team()) && mine->type() == 0 && theirs->type() < 2 &&
        other->attacker().DamageTo(&health_) > 0) {
        Hurt(0x100, true);
    }
    if (!InputLocked()) SideScrollingCreature::OnTouch(mine, other, theirs);
}

void Player::vf0B(void* out) {
    *static_cast<Position*>(out) = (flags118_ & kCameraPointSet) ? cameraPoint_ : focus_->pos;
}

void Player::CameraFollowMe() { gCamera->Follow(this); }

// When a scripted walk arrives: stop there and tell the observers (the
// cutscene waits for it).
void Player::CheckAutopilot() {
    if (!autopilot_ || !autopilot_->Arrived()) return;
    body_->x = autopilot_->targetX + bodyBox_.x * 0x100;
    body_->vx = 0;
    delete autopilot_;
    autopilot_ = nullptr;
    observers().ForEach([](void* o) { static_cast<PlayerObserver*>(o)->OnEvent08(); });
}

void Player::ClampToLevel() {
    const BackgroundLayer* bg = gDisplay->map.layers[sprite_->oam()->layerIndex];
    Fixed left = bg->ScrollX();
    const Fixed top = bg->ScrollY();
    if (flags119_ & kClampX) {
        if (body_->x < left || body_->x > left + 0xe400) {
            body_->x = body_->x < left ? left : left + 0xe400;
        }
    }
    if (flags119_ & kClampY) {
        if (body_->y < top || body_->y > top + 0xa000) body_->y = body_->y < top ? top : top + 0xa000;
    }
}

// Spikes and pits: tile 0xff kills, tiles 0x80 / 0x81 hurt one point. Six
// points of the body are tested; the first hit ends it.
void Player::CheckHazards() {
    for (s32 i = 0; i < 6; ++i) {
        Position p = {body_->x, body_->y};
        const Fixed w = body_->width * 0x100, h = body_->height * 0x100;
        switch (i) {
            case 0: p.y += h; break;
            case 1: p.y += h; p.x += w; break;
            case 2: p.y += h - 0x800; break;
            case 3: p.y += h - 0x800; p.x += w; break;
            case 4: break;
            case 5: p.x += w; break;
        }
        const u8 tile = TileAt(p);
        if (tile == 0xff) {
            Hurt(100 << 8, true);
            return;
        }
        if (tile == 0x80 || tile == 0x81) {
            Hurt(1 << 8, true);
            return;
        }
    }
}

// ------------------------------------------------------------------ input
bool Player::LeftHeld() const {
    if (autopilot_) return autopilot_->LeftHeld();
    return KeyHeld(kKeyLeft);
}
bool Player::RightHeld() const {
    if (autopilot_) return autopilot_->RightHeld();
    return KeyHeld(kKeyRight);
}
bool Player::DownHeld() const { return KeyHeld(kKeyDown); }
bool Player::UpHeld() const { return KeyHeld(kKeyUp); }
bool Player::BHeld() const { return KeyHeld(kKeyB); }
bool Player::ForwardHeld() const {
    if (autopilot_) return FacingRight() ? autopilot_->RightHeld() : autopilot_->LeftHeld();
    return KeyHeld(FacingRight() ? kKeyRight : kKeyLeft);
}
bool Player::BackHeld() const {
    if (autopilot_) return FacingRight() ? autopilot_->LeftHeld() : autopilot_->RightHeld();
    return KeyHeld(FacingRight() ? kKeyLeft : kKeyRight);
}
bool Player::APressed() const { return !InputLocked() && (gKeypad->local.pressed & kKeyA) != 0; }

void Player::TurnAround() { facingLeft_ = FacingRight(); }

// ------------------------------------------------------------------ motion
void Player::Accelerate(Fixed accel, Fixed decel, Fixed max) {
    const s32 vx = body_->vx;
    if ((FacingRight() && vx > max) || (!FacingRight() && vx < -max)) {
        SlowTo(decel, max);  // faster than allowed: brake
        return;
    }
    s32 v;
    if (FacingRight()) {
        v = vx + accel;
        if (v > max) v = max;
    } else {
        v = vx - accel;
        if (v < -max) v = -max;
    }
    body_->vx = s16(v);
}

void Player::SlowTo(Fixed decel, Fixed max) {
    s32 vx = body_->vx;
    if (vx < 0) {
        if (vx < -max) {
            vx += decel;
            if (vx > -max) vx = -max;
        }
    } else if (vx > max) {
        vx -= decel;
        if (vx < max) vx = max;
    }
    body_->vx = s16(vx);
}

void Player::RiseBy(Fixed accel, Fixed max) {
    s32 v = body_->vy - accel;
    if (v < -max) v = -max;
    body_->vy = s16(v);
}

void Player::SinkBy(Fixed accel, Fixed max) {
    s32 v = body_->vy + accel;
    if (v > max) v = max;
    body_->vy = s16(v);
}

bool Player::SetBodyBox(u8 kind) {
    if (kind == bodyBoxKind_) return true;
    if (kind > 4) return false;  // (the ROM passes a null box on)
    const bool ok = TrySetBodyBox(kind == 0 ? defaultBodyBox_ : kBodyBoxes[kind - 1]);
    if (ok) bodyBoxKind_ = kind;
    return ok;
}

void Player::SnapToGround() {
    Position p = {body_->x, body_->y + body_->height * 0x100};
    for (;;) {
        if (TileAt(p) != 0) {
            body_->y = p.y - body_->height * 0x100;
            return;
        }
        p.y += 0x100;
    }
}

void Player::PlayAction(u8 action, bool loop) {
    sprite_->SetAnimation(PlayerAnimation(action, 0));
    if (!loop) {
        sprite_->oam()->flags &= ~Sprite::kFinished;
        sprite_->oam()->control |= Sprite::kStopped;
    } else {
        sprite_->oam()->control &= ~Sprite::kStopped;
    }
}

Fixed Player::FrontX() const {
    return body_->x + (FacingRight() ? (bodyBox_.width + 2) * 0x100 : -0x200);
}

// ------------------------------------------------------------------ tile probes
bool Player::OnClimbTiles() const {
    const u8 a = TileAt({sprite_->x(), sprite_->y()});
    const u8 b = TileAt({sprite_->x(), sprite_->y() + bodyBox_.y * 0x100});
    return IsClimbTile(a) && IsClimbTile(b);
}
bool Player::MonkeyBarsOverhead() const {
    if (body_->vy < 0) return false;
    Fixed y = sprite_->y() + bodyBox_.y * 0x100;
    if (body_->vy != 0 && body_->vy < 0x800) y -= 0x400;
    const u8 l = TileAt({sprite_->x() - 0xc00, y});
    const u8 r = TileAt({sprite_->x() + 0xc00, y});
    return (l == kTileMonkeyBars && (r == kTileMonkeyBars || r != 0)) || (r == kTileMonkeyBars && l != 0);
}
bool Player::ClimbTileAbove() const {
    return IsClimbTile(TileAt({sprite_->x(), sprite_->y() + bodyBox_.y * 0x100 - 0x800}));
}
bool Player::HeadroomAbove(s32 height) const {
    const Fixed x0 = body_->x, x1 = body_->x + bodyBox_.width * 0x100 - 0x100;
    const Fixed y = body_->y - height;
    const u8 a = TileAt({x0, y}), b = TileAt({x1, y});
    const u8 c = TileAt({x0, y - 0x800}), d = TileAt({x1, y - 0x800});
    return (a == 0 || a == 2) && (b == 0 || b == 2) && c != 1 && d != 1;
}

s32 Player::WaterDepthAt(Fixed x, Fixed y) const {
    if (TileAt({x, y}) != kTileWater) return 0;
    s32 n = 1;
    while (n < 5 && TileAt({x, y - n * 0x800}) == kTileWater) ++n;
    return n * 8;
}

// Grass, bushes and the like (a softer landing sound and dust).
bool Player::OnPlatformTile() const {
    Position p = {body_->x, body_->y + body_->height * 0x100};
    if (FacingRight()) p.x += bodyBox_.width * 0x100;
    auto soft = [](u8 t) {
        return t == 2 || t == 10 || t == 11 || t == 5 || t == 0x12 || t == 0x22 || t == 0x34 || t == 0x35 ||
               t == 0x44 || t == 0x45;
    };
    if (soft(TileAt(p))) return true;
    p.y += 0x700;
    if (soft(TileAt(p))) return true;
    p.y += 0x700;
    return soft(TileAt(p));
}

void Player::PushOutOfCeiling() {
    Position p = {sprite_->x(), sprite_->y()};
    const u8 a = TileAt(p);
    p.y += 0x700;
    const u8 b = TileAt(p);
    p.y += 0x700;
    const u8 c = TileAt(p);
    if (a != 0 || b != 0 || c != 0) body_->vy = 0x300;
}

// The first point of a type in the current frame, mirrored by the facing.
bool Player::FramePoint(Fixed* x, Fixed* y, u8 type) const {
    const SpriteFrame& f = sprite_->CurrentFrame();
    const SpritePoint* p = f.points();
    u8 n = f.pointCount;
    while (n != 0 && p->type != type) {
        --n;
        ++p;
    }
    if (n == 0) return false;
    *x = FacingRight() ? Fixed(p->x) << 8 : -(Fixed(p->x) << 8);
    *y = Fixed(p->y) << 8;
    return true;
}

// ------------------------------------------------------------------ camera
void Player::SetCameraLeadX(Fixed lead, Fixed speed) {
    Fixed target = lead < 0 ? -lead : lead;
    if (!FacingRight()) target = -target;
    focusOffset_->target.x = target;
    focusOffset_->maxSpeed.x = speed;
    // Moving the offset a long way towards the new target starts from where
    // the camera is now.
    const Fixed now = focus_->pos.x - sprite_->x();
    const Fixed cur = focusOffset_->pos.x;
    if ((cur < now && focusOffset_->target.x - cur > 0x500) || (now < cur && cur - focusOffset_->target.x > 0x500)) {
        focusOffset_->pos.x = now;
    }
}

void Player::SetCameraOffsetY(Fixed offset, Fixed speed) {
    if (flags11a_ & kRising) return;
    focusOffset_->target.y = offset;
    focusOffset_->maxSpeed.y = speed;
    const Fixed now = focus_->pos.y - sprite_->y();
    const Fixed cur = focusOffset_->pos.y;
    if ((now > cur && focusOffset_->target.y - cur > 0x500) || (now < cur && cur - focusOffset_->target.y > 0x500)) {
        focusOffset_->pos.y = now;
    }
}

void Player::UpdateCamera() {
    Fixed lead = focusOffset_->target.x < 0 ? -focusOffset_->target.x : focusOffset_->target.x;
    focusOffset_->target.x = FacingRight() ? lead : -lead;
    focusOffset_->Update();
    focus_->target = {sprite_->x() + focusOffset_->pos.x, sprite_->y() + focusOffset_->pos.y};
    focus_->Update();
}

// ------------------------------------------------------------------ water and air
void Player::EnterWater(bool diving) {
    flags118_ |= kSwimming;
    GravityOff();
    SetBodyBox(1);
    LookAhead();
    ChangeState(diving ? kStartSwimmingState : kSwimState);
}

void Player::LeaveWater() {
    flags118_ &= ~kSwimming;
    GravityOn();
    SetBodyBox(0);
    Fall(true);
}

void Player::Fall(bool stopFalling) {
    jump_->Fall();
    fallStartY_ = 0;
    if (stopFalling && body_->vy > 0) body_->vy = 0;
    ChangeState(kInAirState);
}

void Player::Jump() {
    jump_->Jump();
    fallStartY_ = 0;
    ChangeState(kInAirState);
    PlayGameSound(8);
}

void Player::Land() {
    PlayGameSound(OnPlatformTile() ? 10 : 9);
    ChangeState(ForwardHeld() ? kLandRunState : kLandState);
}

void Player::LetGoOfRope() {
    PlayGameSound(8);
    Position v = {body_->vx, body_->vy};
    if (VectorLength(&v) > 0x500) {
        NormalizeVector(&v);
        v = {FixMul(v.x, 0x500), FixMul(v.y, 0x500)};
    }
    Fall(true);
    body_->vx = s16(v.x);
    body_->vy = s16(v.y);
}

// While airborne: land, or bounce on a trampoline that asked for it.
bool Player::CheckLanding() {
    if (flags119_ & kJumpRequest) {
        jump_->Update();
        if (OnGroundNow()) {
            sprite_->SetFixedPosition(body_->x - bodyBox_.x * 0x100, body_->y - bodyBox_.y * 0x100);
            Land();
            return true;
        }
    }
    if (body_->vy > 0) {
        if (fallStartY_ == 0) fallStartY_ = body_->y;
        if ((flags119_ & kBounceRequest) && body_->vy >= 0) {  // 0x08042f5c
            ChangeState(kTrampolineState);
            return true;
        }
    }
    return false;
}

bool Player::CanBounce() const {
    return InAirNow() || !(Is(kTeeterState) || Is(kClimbOntoLedgeState));
}

// Swimming: A swims up, otherwise he sinks; slower rising near the surface.
void Player::UpdateSwimSpeed() {
    if (APressed()) RiseBy(tuning_->swimUpAccel, tuning_->swimUpMax);
    else SinkBy(tuning_->swimSinkAccel, tuning_->swimSinkMax);
    if (HeadroomAbove(0x400) && body_->vy < 0) body_->vy = s16(FixMul(body_->vy, 0xe6));
}

// ------------------------------------------------------------------ balloons
bool Player::GrabBalloon(Entity* balloon) {
    if (!balloon || (flags_9b_ & 4)) return false;
    balloon_ = balloon;
    ChangeState(kBalloonFloatState);
    return true;
}

void Player::DropBalloon() {
    if (balloon_ && !(flags_9b_ & 4)) {
        balloon_ = nullptr;
        Fall(true);
    }
}

// ------------------------------------------------------------------ ropes
void Player::CheckRopeGrab() {
    if ((flags118_ & kOnRope) || (flags_9b_ & 4) || (flags118_ & kLevelDone) || !rope_) return;
    rope_->Pump(Fixed(body_->vx) << 8, ropeDistance_);
    ChangeState(kSwingOnRopeState);
}

SideScrollingPlayer* gPlayer = nullptr;  // 0x030020d8

// 0x0804f158: rows of three animation numbers at 0x0806e634 (in ROM data),
// one row per action; actions 27, 36 and 41 have none and give 0.
u8 PlayerAnimation(u8 action, u32 variant) {
    static const s8 kRow[63] = {
        0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
        21, 22, 23, 24, 25, 26, -1, 27, 28, 29, 30, 31, 32, 33, 34, -1, 35, 36, 37, 38, -1,
        39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59};
    if (action > 62 || kRow[action] < 0) return 0;
    const u32* rows = reinterpret_cast<const u32*>(0x0806e634);
    return u8(rows[kRow[action] * 3 + u8(variant)]);
}
}  // namespace game
