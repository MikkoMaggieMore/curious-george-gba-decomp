// SideScrollingPlayer: swimming. Gravity is off in the water; A swims up
// (UpdateSwimSpeed), and A with room above at the surface jumps out.
// Hand-converted from the ROM.
#include "side_scrolling_player_internal.hpp"

namespace game {

// The dive: a splash, and the fall slowed to nothing.
void Player::StartSwimmingState_Enter() {
    SetCameraMode(0);
    PlayAction(0x39, true);
    PlayGameSound(3);
    SpawnSplash(true);
    SetCameraOffsetY(0, 0x800);
    GravityOff();
}

void Player::StartSwimmingState_Update() {
    body_->vy = s16(FixMul(body_->vy, 0xe6));  // 90% a frame
    SlowTo(tuning_->swimDrag, 0);
    if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kSwimState);
}

void Player::StartSwimmingState_Exit() { GravityOn(); }

void Player::SwimState_Enter() {
    flags118_ |= kSwimming;
    PlayAction(0x3c, true);
    if (body_->vy > 0x200) body_->vy = 0x200;
    SetCameraMode(0);
    SetCameraOffsetY(0, 0x800);
    GravityOff();
    lastRope_ = nullptr;
    StopTrail();
}

void Player::SwimState_Update() {
    SlowTo(tuning_->swimDrag, 0);
    UpdateSwimSpeed();
    if (APressed() && HeadroomAbove(0x800)) ChangeState(kJumpOutOfWaterState);
    else if (BackHeld()) ChangeState(kSwimTurnState);
    else if (ForwardHeld()) ChangeState(kSwimForwardState);
}

void Player::SwimState_Exit() {
    flags118_ &= ~kSwimming;
    GravityOn();
}

void Player::SwimForwardState_Enter() {
    SetCameraMode(0);
    flags118_ |= kSwimming;
    GravityOff();
    PlayAction(0x3c, true);
}

void Player::SwimForwardState_Update() {
    Accelerate(tuning_->swimAccel, tuning_->swimAccel * 4, tuning_->swimMaxSpeed);
    UpdateSwimSpeed();
    if (APressed() && HeadroomAbove(0x800)) ChangeState(kJumpOutOfWaterState);
    else if (!ForwardHeld()) ChangeState(kSwimState);
}

void Player::SwimForwardState_Exit() {
    flags118_ &= ~kSwimming;
    GravityOn();
}

void Player::SwimTurnState_Enter() {
    SetCameraMode(0);
    flags118_ |= kSwimming;
    GravityOff();
    PlayAction(0x3b, true);
}

void Player::SwimTurnState_Update() {
    UpdateSwimSpeed();
    if (APressed() && HeadroomAbove(0x800)) ChangeState(kJumpOutOfWaterState);
    else if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kSwimState);
}

void Player::SwimTurnState_Exit() {
    flags118_ &= ~kSwimming;
    GravityOn();
    TurnAround();
}

// Out of the water: rise at 6 pixels a frame until clear of it, then a
// smaller hop and a splash as he lands back on the bank. A ceiling sends him
// back to swimming.
void Player::JumpOutOfWaterState_Enter() {
    SetCameraMode(0);
    PlayGameSound(4);
    PlayAction(0x3a, true);
    GravityOn();
    flags118_ |= kSwimming;
}

void Player::JumpOutOfWaterState_Update() {
    body_->vy = -0x600;
    if (HitCeiling()) {
        ChangeState(kSwimState);
    } else if (!InWater()) {
        body_->vy = -0x200;
        ChangeState(kFinishJumpOutOfWaterState);
    }
}

void Player::JumpOutOfWaterState_Exit() {
    flags118_ &= ~kSwimming;
    GravityOn();
}

void Player::FinishJumpOutOfWaterState_Enter() {
    SetCameraMode(0);
    SpawnSplash(false);
    flags118_ |= kSwimming;
    GravityOn();
}

void Player::FinishJumpOutOfWaterState_Update() {
    if (HitCeiling()) ChangeState(kSwimState);
    else if (sprite_->oam()->flags & Sprite::kFinished) LeaveWater();
}

void Player::FinishJumpOutOfWaterState_Exit() {
    flags118_ &= ~kSwimming;
    GravityOn();
}

}  // namespace game
