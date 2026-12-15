// SideScrollingPlayer: the scripted and special states: level start and
// end, death and respawn, cutscenes, freezing, the trampoline, the balloon,
// and the rocket / bubble / balloon minigames. Hand-converted from the ROM.
#include "game/display.hpp"
#include "game/side_scrolling_pickup.hpp"
#include "side_scrolling_player_internal.hpp"

namespace game {

namespace {
void NotifyEvent08(Player* p) {
    p->observers().ForEach([](void* o) { static_cast<PlayerObserver*>(o)->OnEvent08(); });
}
}  // namespace

// ------------------------------------------------------------------ level start
// The entrance animation depends on the level (by its resource id): most
// levels drop him in (0x38); away from the left edge of some he walks in
// (0x2d).
void Player::LevelWaitStartState_Enter() {
    SetCameraMode(0);
    const u8 level = kLevelInfo[gSession->level].resourceId;
    u8 action;
    switch (level) {
    case 0x33: action = 10; break;
    case 0x34: action = 3; break;
    case 0x35: action = 0x2e; break;
    default: {
        const BackgroundLayer* bg = gDisplay->map.layers[sprite_->oam()->layerIndex];
        const bool dropIn = sprite_->x() < 0xf000 || (level >= 0x2d && level <= 0x31) ||
                            (level == 0x26 && sprite_->y() > (Fixed(bg->MapHeightBlocks()) << 13) - 0xa000);
        action = dropIn ? 0x38 : 0x2d;
        break;
    }
    }
    PlayAction(action, true);
    body_->vx = 0;
}

void Player::LevelWaitStartState_Update() {
    ShowHud();
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kStandState);
}

void Player::LevelWaitStartState_Exit() {}

void Player::LevelStartState_Enter() {
    SetCameraMode(0);
    body_->vx = 0;
    PlayAction(5, true);
}

void Player::LevelStartState_Update() {
    if (InputLocked()) NotifyEvent08(this);
}

void Player::LevelStartState_Exit() {}

// ------------------------------------------------------------------ level end / game end
// The world stops; he alone keeps running.
void Player::LevelEndState_Enter() {
    SetCameraMode(0);
    body_->vx = 0;
    body_->vy = 0;
    PauseAllObjects();
    Resume();
    GravityOff();
    sprite_->Hold();
    PlayMenuSound(0xb);
    Save()->set_clockRunning(false);
}

void Player::LevelEndState_Update() {
    if (InputLocked()) NotifyEvent08(this);
}

void Player::LevelEndState_Exit() {
    sprite_->Unhold();
    PauseAllObjects();  // (as the ROM does)
}

void Player::GameEndState_Enter() {
    SetCameraMode(0);
    body_->vx = 0;
    body_->vy = 0;
    PlayAction(0x12, true);
    PlayEndSong();
}

void Player::GameEndState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished)
        Notify([](PlayerObserver* o) { o->OnEvent07(); });
}

void Player::GameEndState_Exit() {}

// The level-complete dance: no more ticking clock, untouchable.
void Player::LevelCompleteState_Enter() {
    SetCameraMode(0);
    PlayEndSong();
    Save()->set_clockRunning(false);
    if (flags11a_ & kTicking) {
        flags11a_ &= ~kTicking;
        StopSound(&tickSound_);
    }
    flash_ |= 1;          // invincible
    flags_9b_ |= 4;       // no hit boxes
    PlayAction(0x10, true);
}

void Player::LevelCompleteState_Update() {
    Save()->set_clockRunning(false);
    SlowTo(tuning_->v60, 0);
    if (sprite_->oam()->flags & Sprite::kFinished)
        Notify([](PlayerObserver* o) { o->OnEvent07(); });
}

void Player::LevelCompleteState_Exit() {}

// ------------------------------------------------------------------ death
void Player::DieInitialState_Enter() {
    SetCameraMode(3);
    PlayDeathSong();
    if (Save()->field90() != 4) {  // minigames cost no life
        Notify([](PlayerObserver* o) { o->OnEvent15(); });
        if (Save()->lives() != 0) Save()->set_lives(u8(Save()->lives() - 1));
    }
    PlayAction(0x11, true);
    flags118_ &= ~(kBit2 | kDying);
    GravityOn();
    // Fall through everything.
    body_->flags &= ~(Body::kHitsBodies | Body::kSolid);
    body_->flags |= Body::kGhost;
    sprite_->oam()->layer = 0;
}

void Player::DieInitialState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kDieFallState);
    body_->vx = 0;
    body_->vy = -0x300;
}

void Player::DieInitialState_Exit() {}

void Player::DieFallState_Enter() {
    SetCameraMode(3);
    PlayAction(0x11, true);
    flags118_ &= ~kBit2;
    deathFrames_ = 0;
}

void Player::DieFallState_Update() {
    ++deathFrames_;
    if (PickupBusy()) deathFrames_ = 0;
    if (deathFrames_ <= 100) return;
    const u8 lives = Save()->infiniteLives() ? 99 : Save()->lives();
    if (lives == 0) {
        NotifyOutOfLives();
    } else {
        Save()->set_field90(2);
        Notify([](PlayerObserver* o) { o->OnEvent12(); });
    }
}

void Player::DieFallState_Exit() {}

// ------------------------------------------------------------------ respawn
// Fade to black, put him back at the checkpoint with the camera on him,
// fade back, then blink for half a second.
void Player::RespawnFadeDownState_Enter() {
    body_->vx = 0;
    body_->vy = 0;
    gScreenFader->FadeToColour(0x1e, 0);
}

void Player::RespawnFadeDownState_Update() {
    if (!gScreenFader->ColourFadeDone()) return;
    body_->x = respawn_.x + bodyBox_.x * 0x100;
    body_->y = respawn_.y + bodyBox_.y * 0x100 - 0x800;
    MoveSpriteToBody();
    Reset();

    *focusOffset_ = {};
    focusOffset_->accel = {0xa00, 0xa00};
    *focus_ = {};
    focus_->pos = {sprite_->x(), sprite_->y()};
    focus_->maxSpeed = {0x700, 0x700};
    focus_->accel = {0xa00, 0xa00};
    SetCameraLeadX(0x3c00, 0x800);
    SetCameraOffsetY(-0x2800, 0x800);
    focusOffset_->pos = focusOffset_->target;
    focus_->target = {sprite_->x() + focusOffset_->pos.x, sprite_->y() + focusOffset_->pos.y};
    focus_->pos = focus_->target;
    gCamera->SnapTo(focus_->pos);
    flags118_ &= ~kCameraPointSet;

    const s32 hp = Health();
    Notify([hp](PlayerObserver* o) { o->OnEvent00(u32(hp)); });
    facingLeft_ = false;
    PlayAction(0x18, true);
    // Draw one frame in the new place before fading back.
    WaitForVBlank();
    DrawSprites();
    RunTasks();
    gDisplay->RespawnRefresh();
    Save()->set_field90(2);
    Notify([](PlayerObserver* o) { o->OnEvent12(); });
    ChangeState(kRespawnFadeUpState);
}

void Player::RespawnFadeDownState_Exit() { Save()->ClearForRespawn(); }

void Player::RespawnFadeUpState_Enter() { gScreenFader->FadeToNormal(0x1e); }

void Player::RespawnFadeUpState_Update() {
    if (gScreenFader->NormalFadeDone()) ChangeState(kRespawnState);
}

void Player::RespawnFadeUpState_Exit() {}

void Player::RespawnState_Enter() {
    SetCameraMode(0);
    respawnFrames_ = 30;
    body_->vx = 0;
    body_->vy = 0;
}

void Player::RespawnState_Update() {
    if (--respawnFrames_ == 0) ChangeState(kStandState);
    sprite_->SetHidden((respawnFrames_ & 5) != 0);
}

void Player::RespawnState_Exit() { sprite_->SetHidden(false); }

// ------------------------------------------------------------------ cutscenes
void Player::PlayCutsceneSequenceState_Enter() {
    SetCameraMode(0);
    body_->vx = 0;
    body_->vy = 0;
}

void Player::PlayCutsceneSequenceState_Update() {
    if (!(sprite_->oam()->flags & Sprite::kFinished)) return;
    ChangeState(kStandState);
    NotifyEvent08(this);
}

void Player::PlayCutsceneSequenceState_Exit() {}

void Player::ExitCutsceneModeState_Enter() {}

void Player::ExitCutsceneModeState_Update() {
    NotifyEvent08(this);
    if (OnGroundNow()) ChangeState(kStandState);
    else Fall(true);
}

void Player::ExitCutsceneModeState_Exit() {}

void Player::FreezeState_Enter() {
    SetCameraMode(3);
    LockInput(true);
    body_->vx = 0;
    body_->vy = 0;
    sprite_->Hold();
    flags119_ &= ~kJumpRequest;
    GravityOff();
}

void Player::FreezeState_Update() {
    body_->vx = 0;
    body_->vy = 0;
}

void Player::FreezeState_Exit() {
    sprite_->Unhold();
    flags119_ |= kJumpRequest;
}

// Frozen like Freeze; once the bananas have been paid out (and no pickup is
// busy), five frames later the level completes.
void Player::EndOfBonusLevelState_Enter() {
    SetCameraMode(3);
    LockInput(true);
    body_->vx = 0;
    body_->vy = 0;
    sprite_->Hold();
    flags119_ &= ~kJumpRequest;
    health_.flags |= 1;
    bonusEndDelay_ = 5;
    GravityOff();
}

void Player::EndOfBonusLevelState_Update() {
    body_->vx = 0;
    body_->vy = 0;
    if (field124_ == 0 && !PickupBusy()) --bonusEndDelay_;
    if (bonusEndDelay_ == 0) CompleteLevel(2);
}

void Player::EndOfBonusLevelState_Exit() {}

// ------------------------------------------------------------------ trampoline / interact
// Bounce until the trampoline clears the request; A held bounces higher.
void Player::TrampolineState_Enter() {
    SetCameraMode(2);
    LookUp();
    PlayAction(0x3e, true);
    bounceSpeed_ = tuning_->v80;
    lastRope_ = nullptr;
    PlayGameSound(0xb);
}

void Player::TrampolineState_Update() {
    RiseBy(0x200, bounceSpeed_);
    if (KeyHeld(kKeyA)) bounceSpeed_ = tuning_->v84;
    if (!(flags119_ & kBounceRequest)) Fall(false);
}

void Player::TrampolineState_Exit() {
    body_->vy = s16(-bounceSpeed_);
    flags119_ &= ~kBounceRequest;
}

void Player::InteractState_Enter() {
    SetCameraMode(0);
    PlayAction(0x1a, true);
}

void Player::InteractState_Update() {
    SlowTo(tuning_->v60, 0);
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kStandState);
}

void Player::InteractState_Exit() {}

// ------------------------------------------------------------------ balloon
void Player::HoldBalloon() {
    if (balloon_) {
        auto* b = static_cast<SideScrollingCreature*>(balloon_);
        const SpriteFrame& frame = sprite_->CurrentFrame();
        const SpritePoint* p = frame.points();
        for (u8 n = frame.pointCount; n != 0; --n, ++p) {
            if (p->type != 0) continue;  // his hand
            b->body()->x = sprite_->x() + body_->vx - 0x600;
            b->body()->y = sprite_->y() + p->y * 0x100 - 0x2e00 + body_->vy;
        }
    }
    SlowTo(0x19, tuning_->airMaxSpeed);
    if (body_->vy > 0x33 || body_->vy < -0xe6) body_->vy = s16(FixMul(body_->vy, 0xcc));
    if (APressed()) DropBalloon();
}

void Player::BalloonFloatState_Enter() {
    SetCameraMode(0);
    PlayAction(2, true);
    LookUp();
    GravityOff();
    lastRope_ = nullptr;
    StopTrail();
    jump_->Land();
}

// Up rises faster, Down slower; left and right steer.
void Player::BalloonFloatState_Update() {
    const Fixed accel = tuning_->v0c;
    if (UpHeld()) RiseBy(accel, tuning_->v10);
    else if (DownHeld()) RiseBy(accel, tuning_->v18);
    else RiseBy(accel, tuning_->v14);
    if (ForwardHeld()) Accelerate(accel, accel, tuning_->airMaxSpeed);
    else if (BackHeld()) ChangeState(kBalloonFloatTurnState);
    else SlowTo(accel, 0);
    HoldBalloon();
}

void Player::BalloonFloatState_Exit() { GravityOn(); }

void Player::BalloonFloatTurnState_Enter() {
    SetCameraMode(0);
    GravityOff();
    PlayAction(4, true);
}

void Player::BalloonFloatTurnState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kBalloonFloatState);
    HoldBalloon();
}

void Player::BalloonFloatTurnState_Exit() {
    GravityOn();
    TurnAround();
}

// ------------------------------------------------------------------ minigames
void Player::StartMinigame(u8 bodyBox) {
    facingLeft_ = false;
    GravityOff();
    StopTrail();
    if (bodyBox) SetBodyBox(bodyBox);
    Save()->set_field90(4);
    Save()->StartTimer();
    Notify([](PlayerObserver* o) { o->OnEvent16(); });
}

// Rocket: B thrusts (with its sound), left / right steer.
void Player::RocketState_Enter() {
    PlayAction(0x2e, true);
    SetCameraMode(5);
    StartMinigame(3);
}

void Player::RocketState_Update() {
    if (KeyHeld(kKeyB)) {
        RiseBy(0xc, 0x199);
        if (!sound17c_) sound17c_ = PlayGameSound(0x11);
    } else {
        StopSound(&sound17c_);
        sound17c_ = nullptr;
        RiseBy(0xc, 0x10c);
    }
    if (KeyHeld(kKeyLeft)) {
        facingLeft_ = true;  // only to steer: he always faces right
        Accelerate(0xc, 0xc, 0x159);
        facingLeft_ = false;
    } else if (KeyHeld(kKeyRight)) {
        Accelerate(0xc, 0xc, 0x159);
    } else {
        SlowTo(3, 0);
    }
}

void Player::RocketState_Exit() {
    StopSound(&sound17c_);
    sound17c_ = nullptr;
    GravityOn();
}

// Bubble: he floats and turns; A puffs. Pickups (kind 7, every ninth kind
// 8) drift in from the right every 96..160 frames.
void Player::BubbleState_Enter() {
    PlayAction(10, true);
    SetCameraMode(6);
    StartMinigame(0);
    Notify([](PlayerObserver* o) { o->OnEvent14(); });
    bubbleTimer_ = 0;
    bubbleCount_ = 0;
}

void Player::BubbleState_Update() {
    if (KeyHeld(kKeyLeft)) {
        facingLeft_ = true;
        Accelerate(0x4c, 0x4c, 0x280);
    } else if (KeyHeld(kKeyRight)) {
        facingLeft_ = false;
        Accelerate(0x4c, 0x4c, 0x280);
    } else {
        SlowTo(0x4c, 0);
    }
    if (KeyPressed(kKeyA) && sprite_->oam()->animation != PlayerAnimation(9, 0)) {
        PlayAction(9, true);
        PlayGameSound(0xc);
    }
    if ((sprite_->oam()->flags & Sprite::kFinished) && sprite_->oam()->animation != PlayerAnimation(10, 0))
        PlayAction(10, true);
    Notify([](PlayerObserver* o) { o->OnEvent14(); });

    if (++bubbleTimer_ <= 96) return;
    bubbleTimer_ = Random::Instance()->Range(0, 2) << 5;
    u8 kind = 7;
    if (++bubbleCount_ > 8) {
        kind = 8;
        bubbleCount_ = 0;
    }
    const s32 row = Random::Instance()->Range(0, 2);
    SpawnPickup(0x10400, body_->y - (row * 0x1c00 + 0x2000), 0, kind, false);
}

void Player::BubbleState_Exit() { GravityOn(); }

// Balloon minigame: always drifting right; Up / Down climb and sink,
// otherwise the vertical speed eases to nothing.
void Player::BalloonMinigameState_Enter() {
    PlayAction(3, true);
    StartMinigame(4);
    SetCameraLeadX(0x6400, 0x800);
}

void Player::BalloonMinigameState_Update() {
    if (KeyHeld(kKeyUp)) RiseBy(7, 0x100);
    else if (KeyHeld(kKeyDown)) SinkBy(7, 0x100);
    else if (body_->vy < 1) SinkBy(3, 0);
    else RiseBy(3, 0);
    body_->vx = 0x100;
}

void Player::BalloonMinigameState_Exit() { GravityOn(); }

}  // namespace game
