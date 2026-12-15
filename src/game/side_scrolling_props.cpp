// Trampoline, AutoWalker and Rope, hand-converted from the ROM.
#include "game/side_scrolling_props.hpp"
#include "game/side_scrolling_player.hpp"

namespace game {

const char* const SideScrollingTrampoline::kTypeName = "SideScrollingTrampoline";
const char* const SideScrollingAutoWalker::kTypeName = "SideScrollingAutoWalker";
const char* const SideScrollingBalloon::kTypeName = "SideScrollingBalloon";
const char* const SideScrollingRope::kTypeName = "SideScrollingRope";

namespace {
// Level data stores some values as 24-bit signed numbers in a word.
s32 SignExtend24(s32 v) { return s32(u32(v) << 8) >> 8; }
}  // namespace

// ------------------------------------------------------------ SideScrollingTrampoline

using Trampoline = SideScrollingTrampoline;
const Trampoline::SM::State Trampoline::kIdleState = {
    &Trampoline::IdleState_Enter, &Trampoline::IdleState_Update, &Trampoline::IdleState_Exit, "IdleState"};
const Trampoline::SM::State Trampoline::kBounceState = {
    &Trampoline::BounceState_Enter, &Trampoline::BounceState_Update, &Trampoline::BounceState_Exit,
    "BounceState"};

Entity* Trampoline::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Trampoline, 0x10c>())) Trampoline(Fixed(x), Fixed(y), u8(layer), savedState, type, def);
}

Trampoline::SideScrollingTrampoline(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                                    const PlacedObjectDef* def)
    : SideScrollingCreature(0, def->sprite, x, y, layer, savedState, 0, 0, type) {
    sm_.Start(this, kIdleState);
    flags_9b_ &= ~1;  // no gravity
}

void Trampoline::OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox*) {
    SideScrollingPlayer* player = gPlayer;
    if (mine->type() != kSpringBox || other != player || !player->CanBounce()) return;
    player->RequestBounce();
    if (!sm_.Is(kBounceState)) sm_.Change(this, kBounceState);
}

void Trampoline::BounceState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) sm_.Change(this, kIdleState);
}

// ------------------------------------------------------------ SideScrollingAutoWalker

using AutoWalker = SideScrollingAutoWalker;
const AutoWalker::SM::State AutoWalker::kWaitingState = {
    &AutoWalker::WaitingState_Enter, &AutoWalker::WaitingState_Update, &AutoWalker::WaitingState_Exit,
    "WaitingState"};
const AutoWalker::SM::State AutoWalker::kWalkingState = {
    &AutoWalker::WalkingState_Enter, &AutoWalker::WalkingState_Update, &AutoWalker::WalkingState_Exit,
    "WalkingState"};

Entity* AutoWalker::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<AutoWalker, 0x11c>())) AutoWalker(Fixed(x), Fixed(y), u8(layer), savedState, type, def);
}

AutoWalker::SideScrollingAutoWalker(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type,
                                    const PlacedObjectDef* def)
    : SideScrollingCreature(0, def->sprite, x, y, layer, savedState, 0, 0, type) {
    sm_.Start(this, kWalkingState);
}

void AutoWalker::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgWalkerWait) {
        sm_.Change(this, kWaitingState);
    } else {
        stopX_ = msg;
        sm_.Change(this, kWalkingState);  // re-entered even when already walking
    }
}

void AutoWalker::WalkingState_Update() {
    body_->vx = 0x100;
    if (u32(FromFixed(sprite_->x())) > stopX_) sm_.Change(this, kWaitingState);
}

// ------------------------------------------------------------ SideScrollingBalloon

using Balloon = SideScrollingBalloon;
const Balloon::SM::State Balloon::kIdleState = {
    &Balloon::IdleState_Enter, &Balloon::IdleState_Update, &Balloon::IdleState_Exit, "IdleState"};
const Balloon::SM::State Balloon::kFloatingWithPlayerState = {
    &Balloon::FloatingWithPlayerState_Enter, &Balloon::FloatingWithPlayerState_Update,
    &Balloon::FloatingWithPlayerState_Exit, "FloatingWithPlayerState"};
const Balloon::SM::State Balloon::kFloatingWithoutPlayerState = {
    &Balloon::FloatingWithoutPlayerState_Enter, &Balloon::FloatingWithoutPlayerState_Update,
    &Balloon::FloatingWithoutPlayerState_Exit, "FloatingWithoutPlayerState"};
const Balloon::SM::State Balloon::kPoppedState = {
    &Balloon::PoppedState_Enter, &Balloon::PoppedState_Update, &Balloon::PoppedState_Exit, "PoppedState"};
const Balloon::SM::State Balloon::kAppearState = {
    &Balloon::AppearState_Enter, &Balloon::AppearState_Update, &Balloon::AppearState_Exit, "AppearState"};

Entity* Balloon::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Balloon, 0x118>())) Balloon(Fixed(x), Fixed(y), u8(layer), savedState, type, def);
}

Balloon::SideScrollingBalloon(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type, const PlacedObjectDef* def)
    : SideScrollingCreature(0, def->sprite, x, y, layer, savedState, 0, 0, type),
      homeX_(ToFixed(def->x) - ToFixed(8)), homeY_(ToFixed(def->y) - ToFixed(56)) {
    sm_.Start(this, kIdleState);
    flags_9b_ &= ~1;  // no gravity
}

void Balloon::OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox*) {
    SideScrollingPlayer* player = gPlayer;
    if (mine->type() == kGrabBox) {
        // George, hands free, reaching it from more than 24 pixels below its box.
        if (floating_ || other != player || player->HoldingBalloon()) return;
        const Position p = static_cast<PlayerInterface*>(player)->GetPosition();  // interface slot 34
        if (p.y > ToFixed(mine->bottom + 24)) sm_.Change(this, kFloatingWithPlayerState);
    } else if (mine->type() == 0) {
        // An enemy (team 1) touches it while George floats with a balloon.
        if (other->team() == 1 && floating_ && other != player && player->HoldingBalloon())
            sm_.Change(this, kPoppedState);
    }
}

void Balloon::IdleState_Enter() {
    flags_ = (flags_ & ~kFlagActive) | kFlagSpawned;  // bit 4 here: meaning not recovered
    floating_ = 0;
    sprite_->SetAnimation(2);
    body_->x = homeX_;
    body_->y = homeY_;
    sprite_->oam()->priority = 9;
}

void Balloon::FloatingWithPlayerState_Enter() {
    flags_ |= kFlagActive;
    // If George cannot take it, it goes back to idle; the lines after still run
    // (as in the ROM), so it is left marked as floating.
    if (!gPlayer->GrabBalloon(this)) sm_.Change(this, kIdleState);
    floating_ = 1;
    sprite_->SetAnimation(1);
    sprite_->oam()->priority = 8;
}

// George carries it (he moves it). Let go when he falls or dies; pop on spiky
// or solid tiles at the top corners or 32 pixels below them.
void Balloon::FloatingWithPlayerState_Update() {
    const Body& b = *body_;
    const u8 topLeft = TileAt({b.x, b.y});
    const u8 topRight = TileAt({b.x + ToFixed(b.width), b.y});
    const u8 lowLeft = TileAt({b.x, b.y + ToFixed(32)});
    const u8 lowRight = TileAt({b.x + ToFixed(b.width), b.y + ToFixed(32)});
    if (gPlayer->InFallState() || gPlayerInterface->Health() <= 0) {
        sm_.Change(this, kFloatingWithoutPlayerState);
    } else if (PopsOn(topLeft) || PopsOn(topRight) || PopsOn(lowLeft) || PopsOn(lowRight)) {
        sm_.Change(this, kPoppedState);
    }
}

void Balloon::FloatingWithoutPlayerState_Update() {
    body_->vy = kRiseSpeed;
    if (body_->flags & Body::kContactMask) sm_.Change(this, kPoppedState);
}

void Balloon::PoppedState_Enter() {
    floating_ = 0;
    sprite_->SetAnimation(3);
    body_->vy = 0;
    if (gPlayer->heldBalloon() == this) gPlayer->DropBalloon();
}

void Balloon::PoppedState_Update() {
    body_->vx = 0;
    body_->vy = 0;
    if (AnimationDone()) sm_.Change(this, kAppearState);
}

void Balloon::AppearState_Enter() {
    floating_ = 0;
    sprite_->SetAnimation(4);
    body_->x = homeX_;
    body_->y = homeY_;
    body_->vx = 0;
    body_->vy = 0;
}

void Balloon::AppearState_Update() {
    if (AnimationDone()) sm_.Change(this, kIdleState);
}

// ------------------------------------------------------------ SideScrollingRope

Entity* SideScrollingRope::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type,
                                  const PlacedObjectDef*) {
    auto* state = reinterpret_cast<RopeState*>(savedState);
    return new (PoolAlloc(SizedFor<SideScrollingRope, 0x38>())) SideScrollingRope(u16(state->resource), Fixed(x), Fixed(y), u8(layer),
                                                   state, type);
}

SideScrollingRope::SideScrollingRope(u16 resource, Fixed x, Fixed y, u8 layer, RopeState* state, u16 type)
    : SideScrollingObject(resource, x, y, layer, u32(reinterpret_cast<uintptr_t>(state)), type),
      state_(state) {
    SetPriority(u8(Priority() - 1));  // update just before the objects around it
    sprite_->Hold();
    framesPerDegree_ = s32(u32(sprite_->FrameCount()) << 16) / 180;
}

void SideScrollingRope::DefaultState(const PlacedObjectDef* def, u8* out) {
    const auto* d = static_cast<const RopeDef*>(def);
    auto* s = reinterpret_cast<RopeState*>(out);
    s->resource = d->sprite;
    s->speed = d->speed << 8;
    s->angle = 0;
    s->stiffness = SignExtend24(d->stiffness);
    s->maxSpeed = d->maxSpeed << 8;
    s->push = SignExtend24(d->push);
    s->damping = SignExtend24(d->damping);
    s->pumpScale = SignExtend24(d->pumpScale);
    s->length = d->length;
}

void SideScrollingRope::Update() {
    Swing();
    ShowAngle();
    Carry();
    SideScrollingObject::Update();
}

void SideScrollingRope::Swing() {
    RopeState& s = *state_;
    s.speed -= FixMul16(s.angle, s.stiffness);
    // Friction towards zero, never past it.
    if (s.speed > 0) {
        s.speed -= s.damping;
        if (s.speed < 0) s.speed = 0;
    } else if (s.speed < 0) {
        s.speed += s.damping;
        if (s.speed > 0) s.speed = 0;
    }
    if (s.speed > s.maxSpeed) s.speed = s.maxSpeed;
    else if (s.speed < -s.maxSpeed) s.speed = -s.maxSpeed;
    s.angle += s.speed;
}

// -90 degrees shows frame 0, +90 the last frame.
void SideScrollingRope::ShowAngle() {
    s32 frame = FixMul16(framesPerDegree_, state_->angle + (90 << 16)) >> 16;
    const s32 count = sprite_->FrameCount();
    if (frame >= count) frame = count - 1;
    sprite_->SetFrame(u8(frame));
}

void SideScrollingRope::Carry() {
    gPlayerRef->player->UpdateRopeGrab(this, s32(state_->length), state_->angle);
}

}  // namespace game
