// SideScrollingPlayer: the states in the air (InAir, InAirForward,
// InAirTurn) and the landings. The jump itself is PlayerJump's; these steer
// and look for something to catch. Hand-converted from the ROM.
#include "side_scrolling_player_internal.hpp"

namespace game {

// ------------------------------------------------------------------ InAir
void Player::InAirState_Enter() { SetCameraMode(2); }

void Player::InAirState_Update() {
    SlowTo(tuning_->v38, 0);  // drift to a stop without input
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (CheckLanding()) {}
    else if (OnClimbTiles() && ropeRegrabFrames_ == 0) ChangeState(kHangOnRopeState);
    else if (MonkeyBarsOverhead() && barsRegrabFrames_ == 0) ChangeState(kGrabOnMonkeyBarsState);
    else if (ForwardHeld()) ChangeState(kInAirForwardState);
    else if (BackHeld()) ChangeState(kInAirTurnState);
}

void Player::InAirState_Exit() {}

// ------------------------------------------------------------------ InAirForward
void Player::InAirForwardState_Enter() { SetCameraMode(2); }

void Player::InAirForwardState_Update() {
    Accelerate(tuning_->v54, 0, tuning_->v58);
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (CanGrabLedge()) ChangeState(kGrabLedgeState);
    else if (CheckLanding()) {}
    else if (!ForwardHeld()) ChangeState(kInAirState);
    else if (OnClimbTiles() && ropeRegrabFrames_ == 0) ChangeState(kHangOnRopeState);
    else if (MonkeyBarsOverhead() && barsRegrabFrames_ == 0) ChangeState(kGrabOnMonkeyBarsState);
}

void Player::InAirForwardState_Exit() {}

// ------------------------------------------------------------------ InAirTurn
void Player::InAirTurnState_Enter() {
    SetCameraMode(2);
    PlayAction(0x1e, true);
    TurnAround();
}

void Player::InAirTurnState_Update() {
    Accelerate(tuning_->v54, 0, tuning_->v58);
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (OnClimbTiles() && ropeRegrabFrames_ == 0) ChangeState(kHangOnRopeState);
    else if (MonkeyBarsOverhead() && barsRegrabFrames_ == 0) ChangeState(kGrabOnMonkeyBarsState);
    else if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kInAirState);
    else CheckLanding();
}

void Player::InAirTurnState_Exit() { PlayAction(0x1d, true); }

// ------------------------------------------------------------------ landings
// A landing from a fall (Land) or a run (LandRun). Both end with him
// hurtable again.
void Player::LandState_Enter() {
    SetCameraMode(0);
    PlayAction(0x1f, true);
    lastRope_ = nullptr;
    flags11a_ &= ~kBit1;
}

void Player::LandState_Update() {
    PushOutOfCeiling();
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (BounceRequested()) ChangeState(kTrampolineState);
    else if (APressed()) JumpOrDropThrough();
    else if (DownHeld() && CanClimbDownLedge()) ChangeState(kClimbDownLedgeState);
    else if (AtFrontEdge()) ChangeState(kSlideOffLedgeState);
    else if (AtBackEdge()) ChangeState(kSlideOffLedgeBackwardsState);
    else if (NearEdge()) ChangeState(kTeeterState);
    else if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kStandState);
    else SlowTo(tuning_->v60, 0);
}

void Player::LandState_Exit() { SetFlag1(true); }

void Player::LandRunState_Enter() {
    SetCameraMode(1);
    PlayAction(0x20, true);
    lastRope_ = nullptr;
    flags11a_ &= ~kBit1;
}

void Player::LandRunState_Update() {
    Accelerate(tuning_->v54, tuning_->v54, tuning_->v58);
    PushOutOfCeiling();
    if (flags118_ & kDying) ChangeState(kDieInitialState);
    else if (BounceRequested()) ChangeState(kTrampolineState);
    else if (APressed()) Jump();
    else if (!ForwardHeld()) ChangeState(kStandState);
    else if (sprite_->oam()->flags & Sprite::kFinished) ChangeState(kRunState);
}

void Player::LandRunState_Exit() { SetFlag1(true); }

}  // namespace game
