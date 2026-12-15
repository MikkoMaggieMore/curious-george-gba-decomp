// SideScrollingNPC, its sensor and brains, and NPCFriendly, hand-converted
// from the ROM.
#include "game/side_scrolling_npc.hpp"

namespace game {

const char* const SideScrollingNPC::kTypeName = "SideScrollingNPC";
const char* const NPCFriendly::kTypeName = "NPCFriendly";

namespace {
constexpr Fixed kArriveDistance = 0x1900;      // 25 pixels (0x030000e8 and copies)
constexpr Fixed kProbeAhead = 0xf00;           // 15 pixels
constexpr u8 kTurnMarkerTile = 12;
constexpr u32 kShakeRangeSq = 0x9c4000;        // (50 pixels)^2, 24.8
constexpr u32 kDespawnFrames = 180;            // 3 seconds
constexpr u16 kNPCPalettes[24] = {};           // 0x0806dcd0 (stride 4): all 0 in this build

u32 IntSqrt(u32 v) {
    u32 root = 0, rem = 0;
    for (int i = 0; i < 16; ++i) {
        root <<= 1;
        rem = (rem << 2) | (v >> 30);
        v <<= 2;
        if (rem >= root * 2 + 1) {
            rem -= root * 2 + 1;
            ++root;
        }
    }
    return root;
}

// Move v towards target by at most step.
s32 Approach(s32 v, s32 target, s32 step) {
    if (v == target) return v;
    if (target < v) {
        v -= step;
        return v < target ? target : v;
    }
    v += step;
    return v > target ? target : v;
}

void SetFlip(Sprite* s, bool flipped) {
    s->oam()->flags = u8((s->oam()->flags & ~Sprite::kFlipped) | (flipped ? Sprite::kFlipped : 0));
}
}  // namespace

// The unit vector of each direction, 8.8 (0x030000a8, filled in by the static
// constructor 0x0804d608; 0x0804d52c looks one up).
const Entity::Position kNPCDirections[8] = {
    {0, -0x100}, {0xb5, -0xb5}, {0x100, 0}, {0xb5, 0xb5},
    {0, 0x100}, {-0xb5, 0xb5}, {-0x100, 0}, {-0xb5, -0xb5},
};

// ------------------------------------------------------------------ sensor
Entity::Position NPCSensor::PlayerPosition() { return gPlayerInterface->GetPosition(); }

u8 NPCSensor::DirectionToPlayer() const {
    const Entity::Position p = PlayerPosition();
    Entity::Position d = {p.x - npc_->sprite()->x(), p.y - npc_->sprite()->y()};
    NormalizeVector(&d);
    u8 dir = 0;
    if (d.y > -0xed) {
        if (d.y < -0x61) dir = 1;
        else if (d.y < 0x61) dir = 2;
        else dir = d.y < 0xec ? 3 : 4;
    }
    if (dir != 0 && dir != 4 && d.x < 0) dir = u8(8 - dir);
    return dir;
}

u32 NPCSensor::DistanceSquaredToPlayer() const {
    const Entity::Position p = PlayerPosition();
    Entity::Position d = {p.x - npc_->sprite()->x(), p.y - npc_->sprite()->y()};
    return u32(VectorLengthSquared(&d) >> 8);
}

// ------------------------------------------------------------------ brains
// Every brain .cpp in the ROM has its own copy of kArriveDistance, set by a
// static constructor: 0x0804da30 (0x030000e8), 0x0804e658 (0x030000ec),
// 0x0804e9c8 (0x030000f0), 0x0804eb68 (0x030000f4), 0x0804eff4 (0x030000f8).
//
// Constructors and destructors are the compiler's: NPCBrain 0x0804d324 /
// 0x0804d36c, NPCWalkerBrain 0x0804d6d0 / 0x0804d6e8, NPCStanderBrain
// 0x0804e4dc / 0x0804e4f4, the walker copy 0x0804e668 / 0x0804e680,
// NPCLookerBrain 0x0804e9d8 / 0x0804e9f0, NPCGroundWalkerBrain 0x0804eb7c /
// 0x0804eb94.
//
// The ROM also holds one copy of each inherited method per class, which the
// C++ inheritance below covers:
//   walker copy (vtable 0x0200585c): Attach 0x0804e694, Update 0x0804e6c0,
//     Load 0x0804e794, SetMode 0x0804e7fc, WalkToward 0x0804e824, Turn
//     0x0804e8b8, OnIdleStart 0x0804e8d4, Stop 0x0804e8dc, CanTurn 0x0804e8f8,
//     OnMoveStart 0x0804e940.
//   ground walker (vtable 0x0200595c): Load 0x0804eca4, SetMode 0x0804ed0c,
//     WalkToward 0x0804ed34, Turn 0x0804edc8, CanTurn 0x0804ee18, OnMoveStart
//     0x0804ee60.
//   looker (vtable 0x020058dc): Attach 0x0804ea04, Update 0x0804ea24,
//     WalkToward 0x0804ead4, Turn 0x0804eaec, OnIdleStart 0x0804eb04, Stop
//     0x0804eb14, OnMoveStart 0x0804eb38, SetVelocity 0x0804eb50.
Body* NPCBrain::body() const { return npc_->body(); }
Sprite* NPCBrain::sprite() const { return npc_->sprite(); }

void NPCBrain::Update() {
    Body* b = body();
    velocity_ = {b->vx, b->vy};
    velocity_.x = Approach(velocity_.x, target_.x, accel_.x);
    velocity_.y = Approach(velocity_.y, target_.y, accel_.y);
    b->vx = s16(velocity_.x);
    b->vy = s16(velocity_.y);
}

void NPCBrain::SetVelocity(const Entity::Position& v) {
    body()->vx = s16(v.x);
    body()->vy = s16(v.y);
}

void NPCBrain::MoveInDirection(const Fixed* speed) {
    const Entity::Position& d = kNPCDirections[direction_];
    body()->vx = s16(FixMul(d.x, *speed));
    body()->vy = s16(FixMul(d.y, *speed));
}

void NPCBrain::Stop() {
    body()->vx = 0;
    body()->vy = 0;
    target_ = {0, 0};
}

void NPCBrain::FaceDirection(u32 direction) {
    if (direction >= 1 && direction <= 3) SetFlip(sprite(), false);
    else if (direction >= 5 && direction <= 7) SetFlip(sprite(), true);
}

// The point 15 pixels ahead of the body's middle (ahead by the speed, or by
// the facing when standing), 8 pixels above its bottom.
static Entity::Position ProbeAhead(const Body* b, const Sprite* s) {
    Fixed ahead;
    if (b->vx == 0) ahead = (const_cast<Sprite*>(s)->oam()->flags & Sprite::kFlipped) ? -kProbeAhead : kProbeAhead;
    else ahead = b->vx > 0 ? kProbeAhead : -kProbeAhead;
    return {b->x + b->width * 0x80 + ahead, b->y + b->height * 0x100 - 0x800};
}

bool NPCBrain::TurnMarkerAhead() const {
    return npc_->TileAt(ProbeAhead(body(), sprite())) == kTurnMarkerTile;
}

bool NPCWalkerBrain::CliffAhead() const {
    const Body* b = body();
    if (!(b->flags & Body::kOnGround)) return false;
    Entity::Position p = ProbeAhead(b, sprite());
    const u8 above = npc_->TileAt(p);
    p.y += 0x800;
    const u8 level = npc_->TileAt(p);
    p.y += 0x800;
    const u8 below = npc_->TileAt(p);
    return above == 0 && level == 0 && below == 0;
}

void NPCWalkerBrain::Attach(SideScrollingNPC* npc) {
    NPCBrain::Attach(npc);
    npc_->flags_9b_ &= ~1;  // no gravity
    accel_ = {npc_->speed_, npc_->speed_};
}

void NPCWalkerBrain::UpdateWalking(bool checkCliff) {
    const bool right = direction_ >= 1 && direction_ <= 3;
    const SideScrollingNPC* n = npc_;
    const bool blocked = (body()->flags & (1u << 2)) || (body()->flags & (1u << 3)) ||
                         (n->flags_9c_ & (1u << 2)) || (n->flags_9c_ & (1u << 3)) ||
                         (checkCliff && CliffAhead()) || TurnMarkerAhead();
    if (blocked) {
        if (right) {
            if (body()->vx >= 0) {
                blockedRight_ = true;
                blockedLeft_ = false;
            }
        } else if (body()->vx < 1) {
            blockedRight_ = false;
            blockedLeft_ = true;
        }
        Stop();
    }
    NPCBrain::Update();
}

void NPCWalkerBrain::Load(const u32* direction) {
    if (target_.x != 0) {
        Turn(direction);
        return;
    }
    FaceDirection(*direction);
    direction_ = u8(*direction);
}

void NPCWalkerBrain::SetMode(u8 mode) {
    if (mode_ == mode) return;
    sprite()->SetAnimation(ModeAnimation(mode));
    mode_ = mode;
}

bool NPCWalkerBrain::WalkToward(const Entity::Position& p) {
    const Fixed dx = p.x - sprite()->x();
    if (dx > kArriveDistance) {
        const u32 dir = 2;
        Turn(&dir);
        return false;
    }
    if (dx < -kArriveDistance) {
        const u32 dir = 6;
        Turn(&dir);
        return false;
    }
    OnIdleStart();
    return true;
}

void NPCWalkerBrain::OnMoveStart() {
    bool right = direction_ >= 1 && direction_ <= 3;
    if (blockedRight_) {
        right = false;
        direction_ = 6;
        blockedRight_ = false;
    } else if (blockedLeft_) {
        right = true;
        direction_ = 2;
        blockedLeft_ = false;
    }
    npc_->NoteWalk();
    SetFlip(sprite(), !right);
    target_.x = right ? npc_->speed_ : -npc_->speed_;
}

void NPCWalkerBrain::Stop() { NPCBrain::Stop(); }

void NPCGroundWalkerBrain::Attach(SideScrollingNPC* npc) {
    NPCBrain::Attach(npc);
    accel_ = {npc_->speed_, npc_->speed_};
}

void NPCGroundWalkerBrain::OnIdleStart() { target_ = {0, Fixed(npc_->gravity_) << 8}; }

void NPCGroundWalkerBrain::Stop() {
    body()->vx = 0;
    body()->vy = 0;
    target_ = {0, Fixed(npc_->gravity_) << 8};
}

void NPCStanderBrain::Attach(SideScrollingNPC* npc) {
    NPCBrain::Attach(npc);
    npc_->flags_9b_ |= 1;  // gravity
}

void NPCStanderBrain::Load(const u32* direction) {
    if (target_.x != 0) Turn(direction);
    if (*direction != 0) {
        if (*direction < 4) SetFlip(sprite(), false);
        else if (*direction > 4 && *direction < 8) SetFlip(sprite(), true);
    }
}

void NPCStanderBrain::SetMode(u8 mode) {
    if (mode_ != mode) sprite()->SetAnimation(ModeAnimation(mode));
}

void NPCStanderBrain::OnIdleStart() { target_ = {0, Fixed(npc_->gravity_) << 8}; }

void NPCStanderBrain::Stop() {
    body()->vx = 0;
    body()->vy = 0;
    target_ = {0, Fixed(npc_->gravity_) << 8};
}

void NPCLookerBrain::SetMode(u8 mode) {
    if (mode_ == mode) return;
    sprite()->SetAnimation(0);  // 0x0804eb78
    if (mode == 1 || mode == 2) {
        // The animations after the current one face up-right, right... in turn.
        static constexpr u8 kOffset[8] = {2, 1, 0, 0, 0, 0, 4, 3};
        const u8 offset = direction_ < 8 ? kOffset[direction_] : 0;
        sprite()->SetAnimation(u8(sprite()->Animation() + offset));
    }
    mode_ = mode;
}

// ------------------------------------------------------------------ the NPC
using NPC = SideScrollingNPC;
const NPC::SM::State NPC::kIdleState = {&NPC::IdleState_Enter, &NPC::IdleState_Update, &NPC::IdleState_Exit,
                                        "IdleState"};
const NPC::SM::State NPC::kMoveState = {&NPC::MoveState_Enter, &NPC::MoveState_Update, &NPC::MoveState_Exit,
                                        "MoveState"};
const NPC::SM::State NPC::kTurnState = {&NPC::TurnState_Enter, &NPC::TurnState_Update, &NPC::TurnState_Exit,
                                        "TurnState"};
NPC* NPC::sFirst = nullptr;
NPC* NPC::sLast = nullptr;
NPC* NPC::sCursor = nullptr;
s32 NPC::sCount = 0;
s32 NPC::sCursorIndex = 0;

Entity* NPC::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<NPC, 0x16c>())) NPC(Fixed(x), Fixed(y), u8(layer), reinterpret_cast<const u8*>(savedState),
                                      type, def);
}

Entity* NPC::Spawn(Fixed x, Fixed y, u32 z, u32 id, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<NPC, 0x16c>())) NPC(x, y, u8(z), nullptr, u16(id), def);
}

void NPC::DefaultState(const PlacedObjectDef* def, u8* out) {
    const NPCDef* d = static_cast<const NPCDef*>(def);
    *reinterpret_cast<u32*>(out) = d->direction;
    out[4] = d->frozen;
    out[5] = 0;
    out[6] = 1;
}

NPC::SideScrollingNPC(Fixed x, Fixed y, u8 layer, const u8* savedState, u16 type, const PlacedObjectDef* def)
    : SideScrollingCreature(1, def->sprite, x, y, layer, u32(reinterpret_cast<uintptr_t>(savedState)), 0xa00, 0,
                            type),
      home_{x, y},
      def_(static_cast<const NPCDef*>(def)),
      savedState_(savedState) {
    activeAttacker_ = &touchAttacker_;
    unused118_.SetFrames(0);
    lifetime_.SetFrames(0);
    speed_ = def_->speed;
    SetBrain(def_->brain);
    AddToList();
    health_.max = 0xa00;
    if (!savedState_) {
        brain_->Load(&def_->direction);
        frozen_ = def_->frozen != 0;
    } else {
        brain_->Load(reinterpret_cast<const u32*>(savedState_));
        flags114_ = u8((flags114_ & ~1) | (savedState_[5] & 1));
        frozen_ = savedState_[4] != 0;
        starting_ = savedState_[6];
    }
    sensor_ = new NPCSensor;  // 0x0804c73c
    sensor_->Attach(this);
    if (def_->palette < 24) sprite_->UsePaletteOf(kNPCPalettes[def_->palette]);
    sm_.Start(this, kIdleState);
    sprite_->oam()->priority = 10;  // 0x0804c420
    starting_ = 0;
}

NPC::~SideScrollingNPC() {
    delete brain_;
    delete sensor_;
    RemoveFromList();
}

void NPC::SaveState(u32* out) const {
    out[0] = brain_->direction();
    u8* b = reinterpret_cast<u8*>(out);
    b[4] = frozen_;
    b[5] = flags114_ & 1;
    b[6] = starting_;
}

void NPC::SetBrain(u32 kind) {
    switch (kind) {
        case kBrainGroundWalker:
            brain_ = new NPCGroundWalkerBrain;
            despawn_ = false;
            SleepOffScreen(2);
            break;
        case kBrainWalker:
            brain_ = new NPCWalkerBrain;
            despawn_ = false;
            SleepOffScreen(2);
            break;
        case kBrainWalkerCopy:
            brain_ = new NPCWalkerCopyBrain;
            despawn_ = false;
            SleepOffScreen(2);
            break;
        case kBrainStander:
            brain_ = new NPCStanderBrain;
            despawn_ = false;
            break;
        case kBrainLooker:
            brain_ = new NPCLookerBrain;
            despawn_ = false;
            break;
        case kBrainDespawningWalker:
            brain_ = new NPCWalkerBrain;
            despawn_ = true;
            break;
        case kBrainGroundWalker2:
            brain_ = new NPCGroundWalkerBrain;
            despawn_ = false;
            break;
        default:
            break;  // (the ROM goes on with no brain and would crash below)
    }
    if (despawn_) lifetime_.SetFrames(kDespawnFrames);
    brain_->Attach(this);
    brainKind_ = kind;
}

void NPC::AddToList() {
    if (sCount == 0) {
        sFirst = sLast = this;
        next_ = prev_ = nullptr;
        sCursorIndex = 0;
        sCursor = this;
    } else {
        prev_ = sLast;
        sLast->next_ = this;
        sLast = this;
        next_ = nullptr;
    }
    ++sCount;
}

void NPC::RemoveFromList() {
    if (sCount == 1) {
        sFirst = sLast = sCursor = nullptr;
        sCursorIndex = 0;
    } else if (sFirst == this) {
        if (sCursor == this) {
            sCursor = next_;
            --sCursorIndex;
        }
        sFirst = next_;
        sFirst->prev_ = nullptr;
    } else if (sLast == this) {
        if (sCursor == this) {
            sCursor = sFirst;
            --sCursorIndex;
        }
        sLast = prev_;
        sLast->next_ = nullptr;
    } else {
        if (sCursor == this) {
            sCursor = next_;
            --sCursorIndex;
        }
        prev_->next_ = next_;
        next_->prev_ = prev_;
    }
    --sCount;
}

void NPC::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgHidden) sprite_->SetHidden(true);
    else if (msg == kMsgShown) sprite_->SetHidden(false);
    else if (msg == kMsgDestroyB) Destroy();
}

void NPC::StepPhysics() {
    sm_.Update(this);
    brain_->Update();
    if (despawn_) {
        if (lifetime_.TotalFrames() == 0 && OffScreen()) Destroy();
        lifetime_.Tick();
    }
    if (!OffScreen()) offScreenWalks_ = 0;  // 0x0804d118
    SideScrollingCreature::StepPhysics();
    ResolveSolids();
}

void NPC::OnFrameEvent(const SpritePoint* ev) {
    if (ev->type == 1) {  // a stamp: shake the camera, harder the nearer the player
        const u32 d = sensor_->DistanceSquaredToPlayer() << 8;
        if (d < kShakeRangeSq) {
            const s32 dist = s32(IntSqrt(d));
            if (gCamera->shakeFrames < 2) gCamera->shakeFrames = 2;
            gCamera->shake = 0x800 - dist / 20;
        }
    }
    SideScrollingCreature::OnFrameEvent(ev);
}

void NPC::MakeHurtable() {
    if (!(flags_9b_ & 4) && !(health_.flags & 2) && brainKind_ != 13) flags_9b_ |= 2;
}

void NPC::NoteWalk() {
    if (!sleepOffScreen_) return;
    if (!OffScreen()) {
        flags_ |= kFlagActive;
        offScreenWalks_ = 0;
    }
    if (++offScreenWalks_ >= limit_) flags_ &= ~kFlagActive;
}

void NPC::IdleState_Update() {
    if (!frozen_ && AnimationDone()) sm_.Change(this, kMoveState);
}

void NPC::MoveState_Enter() {
    brain_->SetMode(2);
    brain_->OnMoveStart();
    StopSound(&sound_);
    sound_ = nullptr;  // 0x0800b994: the walking sound was removed
}

void NPC::MoveState_Update() {
    if (!frozen_ && brain_->CanTurn()) sm_.Change(this, kTurnState);
}

void NPC::TurnState_Update() {
    if (AnimationDone()) sm_.Change(this, kMoveState);
}

// ------------------------------------------------------------------ NPCFriendly
const NPCFriendly::SM::State NPCFriendly::kIdleState = {
    &NPCFriendly::IdleState_Enter, &NPCFriendly::IdleState_Update, &NPCFriendly::IdleState_Exit, "IdleState"};
const NPCFriendly::SM::State NPCFriendly::kMoveState = {
    &NPCFriendly::MoveState_Enter, &NPCFriendly::MoveState_Update, &NPCFriendly::MoveState_Exit, "MoveState"};

Entity* NPCFriendly::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<NPCFriendly, 0x134>())) NPCFriendly(Fixed(x), Fixed(y), u8(layer), savedState, type, def);
}

NPCFriendly::NPCFriendly(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type, const PlacedObjectDef* def)
    : SideScrollingCreature(1, def->sprite, x, y, layer, savedState, 0x6400, 0, type),
      def_(static_cast<const NPCFriendlyDef*>(def)) {
    flags_9b_ &= ~2;  // cannot be hurt
    accel_ = {def_->speed, def_->speed};
    if (def_->direction >= 5 && def_->direction <= 7) SetFlip(sprite_, true);
    sm_.Start(this, kIdleState);
}

void NPCFriendly::MoveState_Enter() {
    sprite_->SetAnimation(moveAnim_);
    target_ = {FixMul(direction_.x, def_->speed), FixMul(direction_.y, def_->speed)};
}

void NPCFriendly::Walk(const Position& direction) {
    direction_ = direction;
    sm_.Change(this, kMoveState);
}

void NPCFriendly::HandleMessage(Entity*, u32 msg) {
    switch (msg) {
        case kMsgDestroyA:
        case kMsgDestroyB:
            Destroy();
            return;
        case kMsgWalkRight:
            SetFlip(sprite_, false);
            Walk({0x100, 0});
            return;
        case kMsgWalkLeft:
            SetFlip(sprite_, true);
            Walk({-0x100, 0});
            return;
        case kMsgWalkDown:
            SetFlip(sprite_, true);
            Walk({0, 0x100});
            return;
        case kMsgStop:
            sm_.Change(this, kIdleState);
            return;
        default:
            if (msg < 0xff) sprite_->SetAnimation(u8(msg));
            return;
    }
}

void NPCFriendly::Update() {
    sm_.Update(this);
    velocity_ = {body_->vx, body_->vy};
    velocity_.x = Approach(velocity_.x, target_.x, accel_.x);
    velocity_.y = Approach(velocity_.y, target_.y, accel_.y);
    body_->vx = s16(velocity_.x);
    body_->vy = s16(velocity_.y);
    SideScrollingCreature::Update();
}

}  // namespace game
