// SideScrollingTrap, hand-converted from the ROM.
#include "game/side_scrolling_trap.hpp"

namespace game {

const char* const SideScrollingTrap::kTypeName = "SideScrollingTrap";

SoundHandle PlayTrapSound(u16 resource) {
    switch (resource) {
    case 0x25: return PlaySound(0x45, 2);
    case 0x26: return PlaySound(0x43, 4);
    case 0x27:
    case 0x28: return PlaySound(0x44, 3);
    default:   return nullptr;
    }
}

// ------------------------------------------------------------ SideScrollingTrapBase

using TrapBase = SideScrollingTrapBase;
const TrapBase::SM::State TrapBase::kIdleState = {
    &TrapBase::IdleState_Enter, &TrapBase::IdleState_Update, &TrapBase::IdleState_Exit, "IdleState"};
const TrapBase::SM::State TrapBase::kActiveStartState = {
    &TrapBase::ActiveStartState_Enter, &TrapBase::ActiveStartState_Update,
    &TrapBase::ActiveStartState_Exit, "ActiveStartState"};
const TrapBase::SM::State TrapBase::kActiveHoldState = {
    &TrapBase::ActiveHoldState_Enter, &TrapBase::ActiveHoldState_Update,
    &TrapBase::ActiveHoldState_Exit, "ActiveHoldState"};
const TrapBase::SM::State TrapBase::kActiveEndState = {
    &TrapBase::ActiveEndState_Enter, &TrapBase::ActiveEndState_Update,
    &TrapBase::ActiveEndState_Exit, "ActiveEndState"};

SideScrollingTrapBase::SideScrollingTrapBase(u8 team, Fixed x, Fixed y, u8 layer, u32 savedState,
                                             u16 type, const TrapDef* def)
    : SideScrollingCreature(team, def->sprite, x, y, layer, savedState, 0x6400, 0, type),
      def_(def), skipHold_(def->skipHold) {
    activeAttacker_ = &trapAttacker_;
    hold_.Set(0, 0, 0);
    const u16 bits = Body::kHitsBodies | Body::kSolid;
    body_->flags = def->solid ? (body_->flags | bits) : (body_->flags & ~bits);
    flags_9b_ &= ~2;  // cannot be hurt
    sm_.Start(this, kIdleState);
    lastAnimation_ = 0xff;  // 0x08002f0c
}

void SideScrollingTrapBase::Update() {
    sm_.Update(this);
    SideScrollingCreature::Update();
    TrackFrame();
}

void SideScrollingTrapBase::HandleMessage(Entity*, u32 msg) {
    if ((msg == kMsgTrigger || msg == kMsgStart) && sm_.Is(kIdleState)) triggered_ = 1;
}

void SideScrollingTrapBase::IdleState_Update() {
    if (triggered_) sm_.Change(this, kActiveStartState);
}

void SideScrollingTrapBase::ActiveStartState_Enter() {
    sprite_->SetAnimation(1);
    PlayTrapSound(sprite_->oam()->resource);  // the handle is not kept
}

void SideScrollingTrapBase::ActiveStartState_Update() {
    if (!AnimationDone()) return;
    sm_.Change(this, skipHold_ ? kActiveEndState : kActiveHoldState);
}

void SideScrollingTrapBase::ActiveHoldState_Enter() {
    sprite_->SetAnimation(3);
    hold_.SetSeconds(def_->holdTime);  // 0x08002780 (inlined there)
}

void SideScrollingTrapBase::TickHold() {
    hold_.remaining.Tick();
    if (hold_.remaining.TotalFrames() == 0) holdDone_ = 1;
}

void SideScrollingTrapBase::ActiveHoldState_Update() {
    TickHold();
    if (holdDone_ && AnimationDone()) sm_.Change(this, kActiveEndState);
}

void SideScrollingTrapBase::ActiveEndState_Update() {
    if (!AnimationDone()) return;
    SendMessageToTargets(&def_->onDone, this, kMsgTrigger);
    sm_.Change(this, kIdleState);
}

// Remembers the animation and frame shown. When they change the ROM walks the
// new frame's points, but the loop body is empty in this build (frame events
// were compiled out here).
void SideScrollingTrapBase::TrackFrame() {
    const u8 animation = sprite_->Animation();
    const u8 frame = sprite_->Frame();
    lastFrame_ = frame;
    lastAnimation_ = animation;
}

// ------------------------------------------------------------ SideScrollingTrap

Entity* SideScrollingTrap::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type,
                                  const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<SideScrollingTrap, 0x128>())) SideScrollingTrap(Fixed(x), Fixed(y), u8(layer), savedState, type, def);
}

SideScrollingTrap::SideScrollingTrap(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                                     const PlacedObjectDef* def)
    : SideScrollingTrapBase(2, x, y, layer, savedState, type, static_cast<const TrapDef*>(def)) {
    flags_9b_ &= ~0x21;  // no gravity; bit 5 cleared (meaning not recovered)
}

}  // namespace game
