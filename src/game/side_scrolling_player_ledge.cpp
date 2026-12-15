// SideScrollingPlayer: ledges. He slides off edges, grabs a ledge in the
// air, hangs from it (the grip body, 0x080431c0, keeps him there), climbs
// up, or climbs down to hang from the edge he stood on. The animations have
// a variant for a ledge with a wall above (OpenAhead false). Hand-converted
// from the ROM.
#include "side_scrolling_player_internal.hpp"

namespace game {

// ------------------------------------------------------------------ sliding off
void Player::SlideOffLedgeState_Enter() {
    SetCameraMode(0);
    PlayAction(0x18, true);
    body_->vy = s16(tuning_->v5c);
}

void Player::SlideOffLedgeState_Update() {
    if (!CheckGroundMoves() && OnGroundNow()) body_->vx = FacingRight() ? 0x100 : -0x100;
}

void Player::SlideOffLedgeState_Exit() {}

void Player::SlideOffLedgeBackwardsState_Enter() {
    SetCameraMode(0);
    PlayAction(0x18, true);
    body_->vy = s16(tuning_->v5c);
}

void Player::SlideOffLedgeBackwardsState_Update() {
    if (!CheckGroundMoves() && OnGroundNow()) body_->vx = FacingRight() ? -0x100 : 0x100;
}

void Player::SlideOffLedgeBackwardsState_Exit() {}

// ------------------------------------------------------------------ hanging
// GrabLedge plays the catch, then ClingToLedge holds on. From either: Down
// lets go, Up climbs up if there is room, A jumps.
void Player::GrabLedgeState_Enter() {
    SetCameraMode(0);
    PlayAction(OpenAhead() ? 0x22 : 0x27, true);
    StopX();
    CreateGrip();
    flags119_ |= kNoWater;
    FrameBodyBoxOff();
}

void Player::GrabLedgeState_Update() {
    FollowGrip();
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (DownHeld() && GripOnGround()) Fall(true);
    else if (UpHeld() && GripOnGround() && CanClimbUp()) ChangeState(kClimbOntoLedgeState);
    else if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kClingToLedgeState);
    else if (APressed()) Jump();
}

void Player::GrabLedgeState_Exit() {
    flags119_ &= ~kNoWater;
    DestroyGrip();
    FrameBodyBoxOn();
}

void Player::ClingToLedgeState_Enter() {
    PlayAction(OpenAhead() ? 0x23 : 0x28, true);
    StopX();
    CreateGrip();
    flags119_ |= kNoWater;
    SetCameraMode(0);
    FrameBodyBoxOff();
}

void Player::ClingToLedgeState_Update() {
    FollowGrip();
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (DownHeld() && GripOnGround()) Fall(true);
    else if (UpHeld() && GripOnGround() && CanClimbUp()) ChangeState(kClimbOntoLedgeState);
    else if (APressed()) Jump();
}

void Player::ClingToLedgeState_Exit() {
    flags119_ &= ~kNoWater;
    DestroyGrip();
    FrameBodyBoxOn();
}

// ------------------------------------------------------------------ climbing
void Player::ClimbOntoLedgeState_Enter() {
    SetCameraMode(0);
    PlayAction(OpenAhead() ? 0x25 : 0x2a, true);
    RoomToClimbUp(true);  // the body goes up on the ledge at once
    FrameBodyBoxOff();
}

void Player::ClimbOntoLedgeState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kStandState);
}

void Player::ClimbOntoLedgeState_Exit() { FrameBodyBoxOn(); }

// Down at an edge: line up over the edge of the tile behind him, turn round
// and lower himself, then hang.
void Player::ClimbDownLedgeState_Enter() {
    const s32 column = (((sprite_->x() >> 8) + (FacingRight() ? -8 : 8)) & ~7) + 4;
    body_->x = (column + bodyBox_.x) * 0x100;
    body_->y = sprite_->y() + bodyBox_.y * 0x100;
    MoveSpriteToBody();
    SetCameraMode(4);
    PlayAction(DropBelowFront() ? 0x21 : 0x26, true);
    TurnAround();
    FrameBodyBoxOff();
}

void Player::ClimbDownLedgeState_Update() {
    if (!(sprite_->oam()->flags & Sprite::kFinished)) return;
    RoomToHang(true, true);
    MoveSpriteToBody();
    ChangeState(kClingToLedgeState);
}

void Player::ClimbDownLedgeState_Exit() {
    LookAhead();
    FrameBodyBoxOn();
}

}  // namespace game
