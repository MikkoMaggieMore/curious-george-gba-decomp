// SideScrollingPlayer: ropes. Two kinds: the swinging rope object
// (SideScrollingRope; SwingOnRope) and climbable rope / vine tiles (tile
// kinds 4 and 5; HangOnRope, ClimbRope, SlideDownRope, TurnOnRope).
// Hand-converted from the ROM.
#include "side_scrolling_player_internal.hpp"

namespace game {

namespace {
// 16.16 factors: degrees to 256ths of a turn, and degrees to radians.
constexpr s32 kDegreesTo256ths = 0xb60b;
constexpr s32 kDegreesToRadians = 0x477;
}  // namespace

// ------------------------------------------------------------------ swinging rope
// 0x0804036c, called by a rope each frame with its length (pixels) and angle
// (16.16 degrees, 0 straight down): his hand boxes (frame box type 2) catch
// it where they cross it.
void Player::UpdateRopeGrab(Entity* rope, s32 length, s32 angle) {
    if (rope_ || rope == lastRope_) return;
    auto* r = static_cast<SideScrollingRope*>(rope);
    const SpriteFrame& frame = sprite_->CurrentFrame();
    const s32 sx = sprite_->x() >> 8, sy = sprite_->y() >> 8;
    const SpriteBox* box = frame.boxes();
    for (u8 n = frame.boxCount(); n != 0; --n, ++box) {
        if (box->type != 2) continue;
        const s32 left = sx + box->x, top = sy + box->y, right = left + box->width - 1;
        const u8 a = u8(0x40 - (FixMul16(angle, kDegreesTo256ths) >> 16));
        const s32 sin2 = Sin(a) * 2;               // 16.16
        const s32 slope = Tan(u8(0x40 - a)) << 8;  // across per pixel down
        const Fixed ropeTop = r->sprite()->y();
        const Fixed handY = top << 8;
        const s32 depth = (handY - ropeTop) << 8;  // 16.16 pixels below the top
        const s32 ropeX = FixMul16(slope, depth) + (r->sprite()->x() << 8);
        const bool across = ropeX >= (left << 16) && ropeX <= (right << 16);
        const bool along = ropeTop + ((sin2 * length) >> 8) >= handY && ropeTop <= handY;
        if (across && along) {
            rope_ = r;
            ropeDistance_ = (depth / (sin2 >> 8)) << 8;
        }
    }
}

void Player::FollowRope() {
    // Slide down to the end.
    ropeDistance_ += tuning_->ropeSwingStep * 0x100;
    if (ropeDistance_ > Fixed(rope_->Length() << 16)) ropeDistance_ = rope_->Length() << 16;

    // The frame: a still pose when the rope hangs nearly straight and still;
    // otherwise the forward or backward swing animation, its frame picked
    // from the angle (-90..+90 degrees over 160).
    const s32 speed = rope_->Speed();
    const bool still = speed == 0 && rope_->Angle() > -0x20000 && rope_->Angle() < 0x20000;
    const bool forward = (FacingRight() && speed > 0) || (!FacingRight() && speed < 0);
    if (still) {
        PlayAction(0x34, true);
    } else {
        PlayAction(forward ? 0x31 : 0x32, true);
        const Fixed scale = forward ? ropeFrameScaleFwd_ : ropeFrameScaleBack_;
        const s32 angle = FacingRight() ? rope_->Angle() : -rope_->Angle();
        const s32 count = sprite_->FrameCount();
        s32 n = FixMul16(scale, angle + 0x5a0000) >> 16;
        if (n >= count) n = count - 1;
        if (n < 0) n = 0;
        if (!forward) n = count - n - 1;
        sprite_->SetFrame(u8(n));
    }

    // Hang his hand (frame point 0) on the rope, ropeDistance_ along it.
    const s32 degrees = rope_->Angle();
    const u8 a = u8(0x40 - (FixMul16(degrees, kDegreesTo256ths) >> 16));
    const s32 dx = FixMul16(Cos(a) * 2, ropeDistance_);
    const s32 dy = FixMul16(Sin(a) * 2, ropeDistance_);
    Fixed handX = 0, handY = 0;
    FramePoint(&handX, &handY, 0);
    const Fixed x = (dx >> 8) + rope_->sprite()->x() - handX + bodyBox_.x * 0x100;
    const Fixed y = (dy >> 8) + rope_->sprite()->y() - handY + bodyBox_.y * 0x100;

    // His velocity: the tangent of the swing (used when he lets go).
    const u8 b = u8((FixMul16(degrees, kDegreesTo256ths) >> 16) - 0x40);
    const s32 omega = FixMul16(rope_->Speed(), kDegreesToRadians);
    const s32 v = FixMul16(omega, ropeDistance_);
    body_->vx = s16(FixMul16(v, -2 * Sin(b)) >> 8);
    body_->vy = s16(FixMul16(v, -2 * Cos(b)) >> 8);
    body_->x = x;
    body_->y = y;
}

void Player::SwingOnRopeState_Enter() {
    SetCameraMode(0);
    flags118_ |= kOnRope;
    sprite_->Hold();  // FollowRope picks the frames
    // Frames per degree of swing for each direction (16.16, over 160).
    PlayAction(0x31, true);
    ropeFrameScaleFwd_ = (Fixed(sprite_->FrameCount()) << 16) / 160;
    PlayAction(0x32, true);
    ropeFrameScaleBack_ = (Fixed(sprite_->FrameCount()) << 16) / 160;
    SetCameraOffsetY(0x500, 0x800);
}

void Player::SwingOnRopeState_Update() {
    s32 lead = rope_->Speed() >> 12;  // look the way he swings
    if (!FacingRight()) lead = -lead;
    SetCameraLeadX((lead + 0x28) * 0x100, 0x800);
    FollowRope();
    if (APressed()) {
        LetGoOfRope();
    } else if (RightHeld()) {
        // Pump the swing, for a second at most per press.
        pushLeftFrames_ = 0;
        if (++pushRightFrames_ < 60) rope_->Push(true);
    } else if (LeftHeld()) {
        pushRightFrames_ = 0;
        if (++pushLeftFrames_ < 60) rope_->Push(false);
    }
}

void Player::SwingOnRopeState_Exit() {
    sprite_->Unhold();
    lastRope_ = rope_;  // not caught again until he touches something else
    flags118_ &= ~kOnRope;
}

// ------------------------------------------------------------------ climbing ropes
void Player::RopeMoves() {
    ropeRegrabFrames_ = 20;
    if (flags118_ & kDying) {
        ChangeState(kDieInitialState);
        return;
    }
    if (!OnClimbTiles()) {
        GravityOn();
        Fall(true);
        return;
    }
    if (OnGroundNow()) {
        GravityOn();
        ChangeState(kStandState);
        return;
    }
    if (!APressed()) return;
    // Jump off: up, and sideways if a direction is held.
    body_->vy = -0x400;
    if (ForwardHeld()) body_->vx = FacingRight() ? 0x200 : -0x200;
    else if (BackHeld()) body_->vx = FacingRight() ? -0x200 : 0x200;
    GravityOn();
    Fall(true);
    PlayGameSound(8);
}

// Centre on the rope's tile column and hang there.
void Player::HangOnRopeState_Enter() {
    SetCameraMode(0);
    PlayAction(0x33, true);
    body_->vx = 0;
    body_->vy = 0;
    body_->x = (((sprite_->x() >> 8) & ~7) + 4 + bodyBox_.x) * 0x100;
    body_->y = sprite_->y() + bodyBox_.y * 0x100;
    MoveSpriteToBody();
    GravityOff();
    SetCameraOffsetY(-0x2800, 0x800);
}

void Player::HangOnRopeState_Update() {
    if (UpHeld() && ClimbTileAbove()) ChangeState(kClimbRopeState);
    else if (DownHeld()) ChangeState(kSlideDownRopeState);
    else if (BackHeld()) ChangeState(kTurnOnRopeState);
    else RopeMoves();
}

void Player::HangOnRopeState_Exit() {}

void Player::ClimbRopeState_Enter() {
    SetCameraMode(0);
    PlayAction(0x2f, true);
    body_->vy = s16(-tuning_->ropeClimbSpeed);
}

void Player::ClimbRopeState_Update() {
    if (!UpHeld() || !ClimbTileAbove()) ChangeState(kHangOnRopeState);
    else RopeMoves();
}

void Player::ClimbRopeState_Exit() {}

void Player::SlideDownRopeState_Enter() {
    SetCameraMode(0);
    PlayAction(0x30, true);
    body_->vy = 0x200;
}

void Player::SlideDownRopeState_Update() {
    if (!DownHeld()) ChangeState(kHangOnRopeState);
    else RopeMoves();
}

void Player::SlideDownRopeState_Exit() {}

void Player::TurnOnRopeState_Enter() {
    SetCameraMode(0);
    PlayAction(0x35, true);
    body_->vx = 0;
    body_->vy = 0;
}

void Player::TurnOnRopeState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kHangOnRopeState);
    else RopeMoves();
}

void Player::TurnOnRopeState_Exit() { TurnAround(); }

}  // namespace game
