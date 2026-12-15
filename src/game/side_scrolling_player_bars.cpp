// SideScrollingPlayer: monkey bars (tile kind 6). Gravity is off while he
// hangs; Down drops him. Hand-converted from the ROM.
#include "side_scrolling_player_internal.hpp"

namespace game {

void Player::BarsMoves() {
    barsRegrabFrames_ = 15;
    body_->vy = 0;
    if (!MonkeyBarsOverhead()) Fall(true);
    else if (OnGroundNow()) ChangeState(kStandState);
    else if (APressed()) Jump();
}

// Catch the bars: his hands go to the middle of the bar tile's row.
void Player::GrabOnMonkeyBarsState_Enter() {
    SetCameraMode(0);
    PlayAction(0x13, true);
    body_->x = sprite_->x() + bodyBox_.x * 0x100;
    body_->y = (((sprite_->y() >> 8) & ~7) + 4 + bodyBox_.y) * 0x100;
    MoveSpriteToBody();
    body_->vy = 0;
    GravityOff();
}

void Player::GrabOnMonkeyBarsState_Update() {
    SlowTo(tuning_->v60, 0);
    if (DownHeld()) Fall(true);  // (and the checks below still run this frame)
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kHangOnMonkeyBarsState);
    else BarsMoves();
}

void Player::GrabOnMonkeyBarsState_Exit() { GravityOn(); }

void Player::HangOnMonkeyBarsState_Enter() {
    SetCameraMode(0);
    PlayAction(0x14, true);
    body_->vy = 0;
    GravityOff();
}

void Player::HangOnMonkeyBarsState_Update() {
    SlowTo(tuning_->v60, 0);
    if (DownHeld()) Fall(true);
    else if (ForwardHeld()) ChangeState(kMoveOnMonkeyBarsState);
    else if (BackHeld()) ChangeState(kTurnOnMonkeyBarsState);
    else BarsMoves();
}

void Player::HangOnMonkeyBarsState_Exit() { GravityOn(); }

void Player::TurnOnMonkeyBarsState_Enter() {
    SetCameraMode(0);
    PlayAction(0x16, true);
    body_->vx = 0;
    body_->vy = 0;
    GravityOff();
}

void Player::TurnOnMonkeyBarsState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kHangOnMonkeyBarsState);
    else BarsMoves();
}

void Player::TurnOnMonkeyBarsState_Exit() {
    TurnAround();
    GravityOn();
}

void Player::MoveOnMonkeyBarsState_Enter() {
    SetCameraMode(0);
    PlayAction(0x15, true);
    GravityOff();
}

void Player::MoveOnMonkeyBarsState_Update() {
    body_->vy = 0;
    Accelerate(tuning_->barsAccel, tuning_->barsAccel, tuning_->barsMaxSpeed);
    if (DownHeld()) Fall(true);
    else if (BackHeld()) ChangeState(kTurnOnMonkeyBarsState);
    else if (!ForwardHeld()) ChangeState(kHangOnMonkeyBarsState);
    else BarsMoves();
}

void Player::MoveOnMonkeyBarsState_Exit() { GravityOn(); }

}  // namespace game
