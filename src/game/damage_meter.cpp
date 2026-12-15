// DamageMeter (0x08025fa0..0x08026464). Hand-converted from the ROM.
#include "game/side_scrolling_damagable.hpp"

namespace game {

const DamageMeter::SM::State DamageMeter::kAppearState = {
    &DamageMeter::AppearState_Enter, &DamageMeter::AppearState_Update,
    &DamageMeter::AppearState_Exit, "AppearState"};
const DamageMeter::SM::State DamageMeter::kActionState = {
    &DamageMeter::ActionState_Enter, &DamageMeter::ActionState_Update,
    &DamageMeter::ActionState_Exit, "ActionState"};
const DamageMeter::SM::State DamageMeter::kDisappearState = {
    &DamageMeter::DisappearState_Enter, &DamageMeter::DisappearState_Update,
    &DamageMeter::DisappearState_Exit, "DisappearState"};
// What is left once it has gone: the ROM leaves the action state's update and
// exit in place without entering anything (and keeps the name).
const DamageMeter::SM::State DamageMeter::kGoneState = {
    &DamageMeter::GoneState_Enter, &DamageMeter::ActionState_Update,
    &DamageMeter::ActionState_Exit, "DisappearState"};

DamageMeter::~DamageMeter() {
    if (bar_) bar_->Release();
    if (frame_) frame_->Release();
}

// A level per scale_ hit points; anything above zero shows at least level 1.
void DamageMeter::SetValue(s32 hp) {
    s32 level = s32((s64(scale_) * hp) >> 8) >> 8;
    if (hp != 0 && level == 0) level = 1;
    bar_->SetAnimation(u8(level));
}

void DamageMeter::Hide() {
    bar_->SetHidden(true);
    if (frame_) frame_->SetHidden(true);
}

void DamageMeter::Disappear() { sm_.Change(this, kDisappearState); }

void DamageMeter::AppearState_Enter() { bar_->SetAnimation(u8(bar_->AnimationCount() - 1)); }

void DamageMeter::AppearState_Update() {
    if (bar_->oam()->flags & Sprite::kFinished) sm_.Change(this, kActionState);
}

// The appear animation from its middle, stopped.
void DamageMeter::DisappearState_Enter() {
    bar_->SetAnimation(u8(bar_->AnimationCount() - 1));
    bar_->SetFrame(u8(bar_->FrameCount() - 1));
    bar_->SetFrame(u8(bar_->FrameCount() / 2));
    bar_->oam()->flags &= ~Sprite::kFinished;
    bar_->oam()->control |= Sprite::kStopped;
}

void DamageMeter::DisappearState_Update() {
    if (!(bar_->oam()->flags & Sprite::kFinished)) return;
    Hide();
    sm_.Change(this, kGoneState);
}

}  // namespace game
