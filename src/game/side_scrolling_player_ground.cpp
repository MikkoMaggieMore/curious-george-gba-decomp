// SideScrollingPlayer: the states on the ground (stand, idle, run, dash, turn,
// crawl, teeter), the camera modes and the tile probes they and the ledge
// states use. Hand-converted from the ROM.
#include "game/display.hpp"
#include "side_scrolling_player_internal.hpp"

namespace game {

// ------------------------------------------------------------------ camera modes
// 0x08048424: how quickly the camera focus follows him (Follower accel and
// speed limit, per axis) and where it looks. Ignored once mode 7 is on.
//   0 standing, walking   1 dashing    2 in the air     3 fixed
//   4 on a rope           5 swimming   6 fixed, low     7 rising level
//   8 slow (cutscenes)
void Player::SetCameraMode(u8 mode) {
    if (flags11a_ & kRising) return;
    Follower* f = focus_;
    auto set = [f](Fixed speedX, Fixed speedY, Fixed accel) {
        f->maxSpeed = {speedX, speedY};
        f->accel = {accel, accel};
    };
    switch (mode) {
    case 0:
        set(0x300, 0x300, 0x100);
        SetCameraLeadX(0x3c00, 0x800);
        SetCameraOffsetY(-0x2800, 0x800);
        break;
    case 1:
        set(0x700, 0x700, 0x600);
        SetCameraLeadX(0x3c00, 0x800);
        SetCameraOffsetY(-0x2800, 0x800);
        break;
    case 2: set(0x700, 0x700, 0x700); break;
    case 3: set(0, 0, 0); break;
    case 4:
        set(0x700, 0x700, 0x700);
        SetCameraLeadX(0x1e00, 0x800);
        SetCameraOffsetY(-0x2800, 0x800);
        break;
    case 5:
        set(0x700, 0x700, 0x700);
        SetCameraLeadX(0, 0x800);
        SetCameraOffsetY(-0x4600, 0x800);
        break;
    case 6:
        set(0, 0, 0);
        SetCameraLeadX(0, 0x800);
        SetCameraOffsetY(-0x4600, 0x800);
        break;
    case 7:
        set(0x300, 0x66, 0x100);
        SetCameraLeadX(0x3c00, 0x800);
        SetCameraOffsetY(-0x1f400, 0x800);
        flags11a_ |= kRising;
        break;
    case 8: set(0x80, 0x80, 0x100); break;
    default: break;
    }
}

// ------------------------------------------------------------------ tile probes
Fixed Player::LevelWidth() const {
    return Fixed(gDisplay->map.layers[sprite_->oam()->layerIndex]->MapWidthBlocks()) << 13;
}

bool Player::EdgeAhead(s32 near, s32 far) const {
    if (!OnGroundNow()) return false;
    const s32 dir = FacingRight() ? 1 : -1;
    const Position nearPoint = {sprite_->x() + dir * near * 0x100, sprite_->y() + 0x700};
    const Position farPoint = {sprite_->x() + dir * far * 0x100, sprite_->y() + 0x700};
    const Position abovePoint = {farPoint.x, farPoint.y - 0x800};
    const u8 nearTile = TileAt(nearPoint);
    return TileAt(farPoint) == 0 && TileAt(abovePoint) == 0 && IsSolidTile(nearTile);
}

bool Player::NearEdge() const {
    if (body_->carryVx) return false;  // on a moving object: no edge to teeter on
    return EdgeAhead(-12, 6);
}

bool Player::CrawlSpaceAhead() const {
    const Position p = {sprite_->x() + (FacingRight() ? 0x200 : -0x800), sprite_->y() - 0x800};
    return TileAt(p) == kTileCrawlSpace;
}

// The three probes below measure from the body's front edge, at the bottom
// of the body box.
bool Player::OpenAhead() const {
    const Fixed bottom = sprite_->y() + (bodyBox_.y + bodyBox_.height) * 0x100;
    const Position p = {body_->x + (FacingRight() ? (bodyBox_.width + 7) * 0x100 : -0x700), bottom - 0x800};
    return TileAt(p) == 0;
}

bool Player::DropBelowFront() const {
    const Fixed bottom = sprite_->y() + (bodyBox_.y + bodyBox_.height) * 0x100;
    const Position p = {body_->x + (FacingRight() ? (bodyBox_.width - 4) * 0x100 : 0x300), bottom + 0x1400};
    return TileAt(p) == 0;
}

bool Player::WaterAhead(s32 dy) const {
    const Fixed bottom = sprite_->y() + (bodyBox_.y + bodyBox_.height) * 0x100;
    const Position p = {body_->x + (FacingRight() ? (bodyBox_.width + 4) * 0x100 : -0x400), bottom + dy * 0x100};
    return TileAt(p) == kTileWater;
}

bool Player::RoomToClimbUp(bool keep) {
    const Fixed x = body_->x, y = body_->y;
    const s32 up = keep ? 0 : 2;
    bool ok = gPhysics->MoveBody(body_, 0, s16((bodyBox_.y - up) * 0x100), false);
    if (ok) {
        const s16 over = s16((8 - bodyBox_.x) * 0x100);
        ok = gPhysics->MoveBody(body_, FacingRight() ? over : s16(-over), 0, false);
        if (ok && keep) return true;
    }
    body_->x = x;
    body_->y = y;
    return ok;
}

bool Player::RoomToHang(bool keep, bool back) {
    const Fixed x = body_->x, y = body_->y;
    const bool ahead = back ? !FacingRight() : FacingRight();
    const s32 reach = (12 - bodyBox_.x) * 0x100;
    const s32 dx = ahead ? reach : -reach;
    bool ok = gPhysics->MoveBody(body_, s16(dx), 0, false) &&
              gPhysics->MoveBody(body_, 0, s16(-bodyBox_.y * 0x100), false);
    if (ok && x + dx >= LevelWidth()) ok = false;
    if (!ok || !keep) {
        body_->x = x;
        body_->y = y;
    }
    return ok;
}

bool Player::CanClimbDownLedge() {
    if (!OnGroundNow() || body_->vx != 0 || WaterAhead(32)) return false;
    const Position below = {sprite_->x(), ((sprite_->y() >> 8) + bodyBox_.y + bodyBox_.height + 2) << 8};
    if (!IsSolidTile(TileAt(below))) return false;
    // Try the hanging position over the edge of the tile behind him.
    const s32 column = (((sprite_->x() >> 8) + (FacingRight() ? -8 : 8)) & ~7) + 4;
    body_->x = (column + bodyBox_.x) * 0x100;
    body_->y = sprite_->y() + bodyBox_.y * 0x100;
    const bool ok = RoomToHang(false, false);
    body_->x = sprite_->x() + bodyBox_.x * 0x100;
    body_->y = sprite_->y() + bodyBox_.y * 0x100;
    return ok;
}

// 0x080430d4: falling against a wall whose top is just ahead: solid at the
// front 8 pixels below the top of his box, open at the top beside and above
// him.
bool Player::CanGrabLedge() const {
    if (body_->vy <= 0) return false;
    const u16 blocked = FacingRight() ? Body::kBlockedRight : Body::kBlockedLeft;
    if (!(body_->flags & blocked) || WaterAhead(16)) return false;
    const s32 front = FrontX() >> 8;
    if (front >= (LevelWidth() >> 8)) return false;
    const s32 top = (sprite_->y() >> 8) + bodyBox_.y;
    const u8 wall = TileAt({front << 8, (top + 8) << 8});
    const u8 above = TileAt({front << 8, top << 8});
    const u8 overhead = TileAt({sprite_->x(), top << 8});
    return wall != 0 && above == 0 && overhead == 0;
}

void Player::CreateGrip() {
    if (grip_) return;
    grip_ = gPhysics->CreateBody(FrontX(), ((sprite_->y() >> 8) + bodyBox_.y - 1) * 0x100, 1, 1,
                                 sprite_->oam()->layerIndex);
    grip_->vx = body_->vx;
    grip_->vy = body_->vy;
}

void Player::DestroyGrip() {
    gPhysics->DestroyBody(grip_);
    grip_ = nullptr;
}

// Hang from the grip: it falls and is carried like a body; he follows it.
void Player::FollowGrip() {
    ApplyGravity(grip_);
    body_->x = grip_->x + (FacingRight() ? (-2 - bodyBox_.width) * 0x100 : 0x200);
    body_->y = grip_->y + 0x100;
    body_->vx = grip_->vx;
    body_->vy = grip_->vy;
}

// ------------------------------------------------------------------ shared ground moves
void Player::JumpOrDropThrough() {
    if (KeyHeld(kKeyDown) && OnPlatformTile()) {
        // Down+A: drop through the platform.
        body_->y = sprite_->y() - body_->height * 0x100 + 0xc00;
        Fall(true);
    } else {
        Jump();
    }
}

bool Player::CheckGroundMoves() {
    PushOutOfCeiling();
    if (flags118_ & kDying) {
        ChangeState(kDieInitialState);
        return true;
    }
    if (APressed()) {
        JumpOrDropThrough();
        return true;
    }
    if (InAirNow()) {
        Fall(true);
        return true;
    }
    if (ForwardHeld()) {
        ChangeState(kRunState);
        return true;
    }
    if (BackHeld()) {
        ChangeState(kTurnState);
        return true;
    }
    if (KeyPressed(kKeyR) && (flags119_ & kTouchedCurious)) {
        ChangeState(kInteractState);
        return true;
    }
    SlowTo(tuning_->v60, 0);
    return false;
}

// ------------------------------------------------------------------ Stand
void Player::StandState_Enter() {
    SetCameraMode(0);
    PlayAction(0x18, true);
    idleTimer_ = Random::Instance()->Range(0, 59) + 60;
    upFrames_ = downFrames_ = 0;
    lastRope_ = nullptr;
    if (OnGroundNow()) flags11a_ &= ~kBit1;
    CheckGroundMoves();
}

void Player::StandState_Update() {
    // Standing still in a cutscene: the script may go on.
    if (InputLocked() && !autopilot_ && body_->vx == 0)
        observers().ForEach([](void* o) { static_cast<PlayerObserver*>(o)->OnEvent08(); });
    if (idleTimer_ != 0) --idleTimer_;
    if (InputLocked()) idleTimer_ = Random::Instance()->Range(0, 239) + 120;

    if (CheckGroundMoves()) return;
    if (DownHeld() && CanClimbDownLedge()) {
        ChangeState(kClimbDownLedgeState);
        return;
    }
    if (AtFrontEdge()) {
        ChangeState(kSlideOffLedgeState);
    } else if (AtBackEdge()) {
        ChangeState(kSlideOffLedgeBackwardsState);
    } else if (!InputLocked() && NearEdge()) {
        ChangeState(kTeeterState);
    } else if (CanBeHurt() && idleTimer_ == 0) {
        ChangeState(kIdleState);
    } else if (BounceRequested()) {
        ChangeState(kTrampolineState);
    } else if (UpHeld()) {
        idleTimer_ = 120;
        if (++upFrames_ == 10) {
            PlayAction(0x2c, true);
            LookUp();
        }
    } else if (DownHeld()) {
        idleTimer_ = 120;
        if (++downFrames_ == 10) {
            PlayAction(0x2b, true);
            LookDown();
        }
    } else {
        upFrames_ = downFrames_ = 0;
        if (sprite_->oam()->animation != PlayerAnimation(0x18, 0)) PlayAction(0x18, true);
        LookAhead();
    }
}

void Player::StandState_Exit() {}

// ------------------------------------------------------------------ Idle
// One of four idle animations; the stretch (8) needs open tiles above
// him on both sides. Each plays sound 0.
void Player::IdleState_Enter() {
    SetCameraMode(0);
    s32 pick = Random::Instance()->Range(0, 4);
    if (pick == 3) {
        const Fixed y = sprite_->y() + bodyBox_.y * 0x100 - 0x1000;
        const u8 left = TileAt({sprite_->x() - 0xa00, y});
        const u8 right = TileAt({sprite_->x() + 0xa00, y});
        if (left != 0 || right != 0) pick = 4;
    }
    u8 action = 0x18;
    if (pick >= 0 && pick <= 3) {
        action = u8(5 + pick);
        PlayGameSound(0);
    }
    PlayAction(action, true);
}

void Player::IdleState_Update() {
    if (CheckGroundMoves()) return;
    if ((sprite_->oam()->flags & Sprite::kFinished) || UpHeld() || DownHeld()) ChangeState(kStandState);
}

void Player::IdleState_Exit() {}

// ------------------------------------------------------------------ Run / Dash
void Player::RunState_Enter() {
    SetCameraMode(0);
    SetBodyBox(0);
    PlayAction(0x36, true);
    lastRope_ = nullptr;
}

void Player::RunState_Update() {
    Accelerate(tuning_->v54, 6, tuning_->v58);
    PushOutOfCeiling();
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (BounceRequested()) ChangeState(kTrampolineState);
    else if (APressed()) Jump();
    else if (InAirNow()) Fall(true);
    else if (!ForwardHeld()) ChangeState(kStandState);
    else if (BHeld()) ChangeState(kDashState);
    else if (CrawlSpaceAhead()) ChangeState(kStandToCrawlState);
}

void Player::RunState_Exit() {}

void Player::DashState_Enter() {
    SetCameraMode(1);
    PlayAction(0x37, true);
    flags119_ &= ~kBit4;
    lastRope_ = nullptr;
    SetCameraLeadX(0x3c00, 0x800);
    SetCameraOffsetY(-0x2800, 0x800);
}

void Player::DashState_Update() {
    Accelerate(tuning_->v54, tuning_->v54, tuning_->v2c);
    PushOutOfCeiling();
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (APressed()) Jump();
    else if (InAirNow()) Fall(true);
    else if (!BHeld() || !ForwardHeld()) ChangeState(kRunState);
    else if (BounceRequested()) ChangeState(kTrampolineState);
    else if (CrawlSpaceAhead()) ChangeState(kStandToCrawlState);
}

void Player::DashState_Exit() {}

// ------------------------------------------------------------------ Turn
void Player::TurnState_Enter() {
    SetCameraMode(0);
    PlayAction(0x19, true);
}

void Player::TurnState_Update() {
    PushOutOfCeiling();
    if (APressed()) Jump();
    else if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kStandState);
    else if (BounceRequested()) ChangeState(kTrampolineState);
    else SlowTo(tuning_->v60, 0);
}

void Player::TurnState_Exit() { TurnAround(); }

// ------------------------------------------------------------------ crawling
void Player::CrawlState_Enter() {
    SetCameraMode(0);
    PlayAction(0x0b, true);
}

void Player::CrawlState_Update() {
    Accelerate(tuning_->v24, tuning_->v24, tuning_->v28);
    if (!CrawlSpaceAhead()) ChangeState(kCrawlToStandState);
    else if (!ForwardHeld()) ChangeState(kCrawlIdleState);
}

void Player::CrawlState_Exit() {}

void Player::CrawlIdleState_Enter() {
    SetCameraMode(0);
    PlayAction(0x0d, true);
    SetCameraLeadX(0x3c00, 0x800);
    SetCameraOffsetY(-0x2800, 0x800);
}

void Player::CrawlIdleState_Update() {
    SlowTo(tuning_->v60, 0);
    if (ForwardHeld()) ChangeState(kCrawlState);
    else if (BackHeld()) ChangeState(kCrawlTurnState);
}

void Player::CrawlIdleState_Exit() {}

void Player::CrawlTurnState_Enter() {
    SetCameraMode(0);
    PlayAction(0x0f, true);
}

void Player::CrawlTurnState_Update() {
    SlowTo(tuning_->v60, 0);
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kCrawlState);
}

void Player::CrawlTurnState_Exit() { TurnAround(); }

void Player::StandToCrawlState_Enter() {
    SetCameraMode(0);
    PlayAction(0x0c, true);
    SetBodyBox(2);
}

void Player::StandToCrawlState_Update() {
    Accelerate(tuning_->v24, tuning_->v24, tuning_->v28);
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kCrawlState);
}

void Player::StandToCrawlState_Exit() {}

void Player::CrawlToStandState_Enter() {
    SetCameraMode(0);
    PlayAction(0x0e, true);
}

void Player::CrawlToStandState_Update() {
    Accelerate(tuning_->v24, tuning_->v24, tuning_->v28);
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(ForwardHeld() ? kRunState : kStandState);
}

void Player::CrawlToStandState_Exit() { SetBodyBox(0); }

// ------------------------------------------------------------------ Teeter
void Player::TeeterState_Enter() {
    SetCameraMode(0);
    PlayAction(0x3d, true);
    body_->vx = 0;
}

void Player::TeeterState_Update() {
    if (CheckGroundMoves()) return;
    if (sprite_->oam()->flags & Sprite::kFinished) {
        ChangeState(kStandState);
    } else if (DownHeld() && CanClimbDownLedge()) {
        ChangeState(kClimbDownLedgeState);
    } else if (NearEdge()) {
        body_->vx = FacingRight() ? -0x40 : 0x40;  // edge back from the drop
    } else {
        body_->vx = 0;
    }
}

void Player::TeeterState_Exit() {}

}  // namespace game
