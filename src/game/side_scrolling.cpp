// SideScrollingObject and SideScrollingCreature: hand-converted from the
// machine C++ in src/decomp/game/SideScrollingObject.cpp and
// SideScrollingCreature.cpp.
#include "game/side_scrolling_creature.hpp"
#include "game/display.hpp"
#include "game/world.hpp"

namespace game {

// ------------------------------------------------------------ SideScrollingObject

const char* const SideScrollingObject::kTypeName = "SideScrollingObject";

SideScrollingObject::SideScrollingObject(u16 resource, Fixed x, Fixed y, u8 layer, u32, u16 type)
    : Entity(type, 0, 0, 0x20) {
    gPersistentObjects->Register(this);
    sprite_ = Sprite::Create(resource, x, y, true);
    SpriteOam* oam = sprite_->oam();
    oam->layerIndex = layer;
    oam->layer = Display::Priority(gDisplay->map.layers[layer]);
    oam->priority = 0x14;
}

SideScrollingObject::~SideScrollingObject() {
    gPersistentObjects->Unregister(this);
    if (sprite_) sprite_->Release();
    sprite_ = nullptr;
}

// ---------------------------------------------------------- SideScrollingCreature

const char* const SideScrollingCreature::kTypeName = "SideScrollingCreature";
extern const u8 kPlayerHitDamage[];  // 0x0806ada0, by difficulty (whole hit points)

SideScrollingCreature::SideScrollingCreature(u8 team, u16 resource, Fixed x, Fixed y, u8 layer,
                                             u32 unused, s32 maxHealth, u32 arg8c, u16 type)
    : SideScrollingObject(resource, x, y, layer, unused, type),
      health_(maxHealth, this), team_(team), arg8c_(arg8c) {
    ReadFrameBoxes();
    body_ = gPhysics->CreateBody(x + bodyBox_.x * 0x100, y + bodyBox_.y * 0x100,
                                 u8(bodyBox_.width), u8(bodyBox_.height), layer);
    body_->flags &= ~Body::kSolid;
    body_->flags &= ~Body::kHitsBodies;
    // Listen to the player, unless this is the player.
    if (gPlayerInterface && gPlayerInterface->Self() != this) gPlayerInterface->AddObserver(&observer_);
}

SideScrollingCreature::~SideScrollingCreature() {
    gPhysics->DestroyBody(body_);
    body_ = nullptr;
    if (gPlayerInterface && gPlayerInterface->Self() != this) gPlayerInterface->RemoveObserver(&observer_);
    delete trail_;
    lastAttacker_.Set(nullptr);
}

void SideScrollingCreature::Update() {
    if (flags_9c_ & 1) flags_9c_ &= ~1;
    StepPhysics();
    if (--pushFrames_ == 0) {
        pushFrames_ = 0;
        pushForce_ = 0;
    }
    SideScrollingObject::Update();
    if (sprite_) lastFrame_ = sprite_->Frame();
}

// Gravity, then the sprite follows the body; frame events run once per new
// frame; this frame's hit boxes are registered.
void SideScrollingCreature::StepPhysics() {
    if (flags_9b_ & 1) ApplyGravity();
    UpdateTrail();
    sprite_->SetFixedX(body_->x - bodyBox_.x * 0x100);
    sprite_->SetFixedY(body_->y - bodyBox_.y * 0x100);
    if (sprite_->Frame() != lastFrame_ || (flags_9c_ & 2)) {
        const SpriteFrame& f = sprite_->CurrentFrame();
        const SpritePoint* ev = f.points();
        for (u8 n = f.pointCount; n != 0; --n, ++ev) {
            flags_9c_ &= ~2;
            OnFrameEvent(ev);
        }
    }
    if (!IsDead() && !(flags_9b_ & 4)) {
        if (flags_9b_ & 0x80) AddBodyHitBox(0);
        AddFrameHitBoxes();
    }
    flags_9c_ &= ~0x0c;
}

bool SideScrollingCreature::TrySetBodyBox(const Box& b) {
    const bool ok = gPhysics->ResizeBody(body_, sprite_->x() + b.x * 0x100, sprite_->y() + b.y * 0x100,
                                         b.width, b.height);
    if (ok) bodyBox_ = b;
    return ok;
}

void SideScrollingCreature::ApplyGravity(Body* b) {
    b->vy = s16(b->vy + gravity_);
    if (b->vy > maxFall_ * 0x100) b->vy = s16(maxFall_ * 0x100);
}

// The physics body's box as a hit box of the given type.
void SideScrollingCreature::AddBodyHitBox(u8 type) {
    HitBox* b = gCollision->NewBox();
    const s16 x = s16(bodyBox_.x + (sprite_->x() >> 8));
    const s16 y = s16(bodyBox_.y + (sprite_->y() >> 8));
    b->left = x;
    b->right = s16(x + bodyBox_.width);
    b->top = y;
    b->bottom = s16(y + bodyBox_.height);
    gCollision->Commit(this, type);
}

// Every box of the current frame, mirrored when the sprite is flipped.
void SideScrollingCreature::AddFrameHitBoxes() {
    const SpriteFrame& f = sprite_->CurrentFrame();
    const SpriteBox* box = f.boxes();
    for (s32 i = 0; i < f.boxCount(); ++i, ++box) {
        HitBox* b = gCollision->NewBox();
        const s16 sx = s16(sprite_->x() >> 8);
        if (!FacingRight()) {
            b->right = s16(sx - box->x);
            b->left = s16(b->right - box->width);
        } else {
            b->left = s16(sx + box->x);
            b->right = s16(b->left + box->width);
        }
        b->top = s16(box->y + (sprite_->y() >> 8));
        b->bottom = s16(b->top + box->height);
        gCollision->Commit(this, box->type);
    }
}

void SideScrollingCreature::OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) {
    // My body against their attack box.
    if ((other->team_ == 2 || team_ != other->team_) && mine->type() == 0 && theirs->type() == 1) {
        const s32 damage = other->attacker().DamageTo(&health_);
        lastAttacker_.Set(other);
        if (damage > 0) TakeDamage(damage);
    }
    // Body against body: the other creature is pushed out of my body box.
    if ((flags_9b_ & 0x40) && mine->type() == 0 && theirs->type() == 0) other->RecordSolid(mine);
}

void SideScrollingCreature::TakeDamage(s32 amount) {
    if (!(flags_9b_ & 2) || health_.hp <= 0) return;
    if (amount < health_.hp) {
        health_.hp -= amount;
        if (health_.hp > health_.max) health_.hp = health_.max;
        if (health_.hp > 0) health_.flags &= ~1;
        OnHurt();
    } else {
        health_.hp = 0;
        if (health_.max < 0) health_.hp = health_.max;
        if (health_.hp > 0) health_.flags &= ~1;
        OnDeath();
        flags_9b_ |= 4;  // no more hit boxes
    }
}

u8 SideScrollingCreature::DirectionTo(const Position& p) const {
    Position d = {p.x - sprite_->x(), p.y - sprite_->y()};
    NormalizeVector(&d);
    u8 dir = 0;
    if (d.y > -0xed) {
        if (d.y < -0x61) dir = 1;
        else if (d.y < 0x61) dir = 2;
        else dir = d.y < 0xec ? 3 : 4;
    }
    if (dir != 4 && dir != 0 && d.x < 0) dir = u8(8 - dir);
    return dir;
}

void SideScrollingCreature::StartTrail(u32 count, u16 rate) {
    if (!trail_) trail_ = new ParticleTrail(sprite_, s32(count), rate);
    else if (trail_->stopping) trail_->stopping = false;
}

void SideScrollingCreature::StopTrail() {
    if (trail_) trail_->stopping = true;
}

void SideScrollingCreature::UpdateTrail() {
    if (!trail_) return;
    trail_->Update();
    if (trail_->stopping && trail_->AllHidden()) {
        delete trail_;
        trail_ = nullptr;
    }
}

// Body box (type 5) and attack box (type 1) from the current frame.
void SideScrollingCreature::ReadFrameBoxes() {
    flags_9b_ &= 0x7f;
    const SpriteFrame& f = sprite_->CurrentFrame();
    const SpriteBox* box = f.boxes();
    for (u8 n = f.boxCount(); n != 0; --n, ++box) {
        const Box b = {box->x, box->y, box->width, box->height};
        if (box->type == 1) {
            attackBox_ = b;
        } else if (box->type == 5) {
            defaultBodyBox_ = b;
            bodyBox_ = b;
            flags_9b_ |= 0x80;
        }
    }
}

// The tile one pixel above the sprite's origin (its feet).
bool SideScrollingCreature::InWater() const {
    return TileAt({sprite_->x(), sprite_->y() - 0x100}) == 3;
}

u8 SideScrollingCreature::TileAt(const Position& p) const {
    const u8* map = *reinterpret_cast<const u8* const*>(gDisplay->map.layers[sprite_->oam()->layerIndex]);
    const Fixed w = map[0] * 0x2000, h = map[1] * 0x2000;  // in 32-pixel blocks
    if (p.x < 0 || p.x >= w || p.y < 0 || p.y >= h) return 1;
    return gDisplay->TileAttribute(p.x, p.y);
}

void SideScrollingCreature::RecordSolid(HitBox* box) {
    s32 i = 0;
    if (solidCount_ != 0) {
        do {
            if (solids_[i] == box) return;
            if (++i > 5) return;
        } while (i != solidCount_);
    }
    solids_[i] = box;
    solidCount_ = i + 1;
}

// Pushes the body sideways out of the solids recorded this frame.
void SideScrollingCreature::ResolveSolids() {
    const Fixed left = body_->x, right = body_->x + body_->width * 0x100;
    for (s32 i = 0; i < solidCount_; ++i) {
        const Fixed boxLeft = solids_[i]->left * 0x100, boxRight = solids_[i]->right * 0x100;
        if (left < boxRight && right > boxRight) {
            gPhysics->MoveBody(body_, s16((boxRight - left) >> 8), 0, false);
            flags_9c_ |= 4;
        } else if (right > boxLeft && left < boxLeft) {
            gPhysics->MoveBody(body_, s16((boxLeft - right) >> 8), 0, false);
            flags_9c_ |= 8;
        }
    }
    solidCount_ = 0;
}

// Off screen by more than 120 px sideways / 80 px vertically (plus half the frame).
bool SideScrollingCreature::OffScreenX() const {
    const Fixed cam = gCamera->x, x = sprite_->x();
    const Fixed half = (sprite_->FrameWidth() >> 1) * 0x100;
    return x + half < cam - 0x7800 || x - half > cam + 0x7800;
}

bool SideScrollingCreature::OffScreenY() const {
    const Fixed cam = gCamera->y, y = sprite_->y();
    const Fixed half = (sprite_->FrameHeight() >> 1) * 0x100;
    return y + half < cam - 0x5000 || y - half > cam + 0x5000;
}

void SideScrollingCreature::TakeHitFromPlayer() {
    if (Entity* player = gPlayerInterface->Self())
        HitBy(player, kPlayerHitDamage[Save()->difficulty()] << 8);
}

void SideScrollingCreature::HitBy(Entity* attacker, s32 damage) {
    lastAttacker_.Set(attacker);
    TakeDamage(damage);
}

void SideScrollingCreature::OnResume() {
    if (trail_) trail_->Resume();
    body_->flags &= ~Body::kPaused;
    SideScrollingObject::OnResume();
}

void SideScrollingCreature::OnPause() {
    if (trail_) trail_->Pause();
    body_->flags |= Body::kPaused;
    SideScrollingObject::OnPause();
}

void SideScrollingCreature::PauseAttached() {
    attached_.ForEach([](void* o) { static_cast<EngineObject*>(o)->Pause(); });
}

void SideScrollingCreature::vf0B(void* out) {
    auto* p = static_cast<Position*>(out);
    p->x = sprite_->x() + body_->vx;
    p->y = sprite_->y() + body_->vy;
}

void SideScrollingCreature::OnFrameEvent(const SpritePoint* ev) {
    if (ev->type == 4) gScreenFader->Flash();
    else if (ev->type == 16) gScreenFader->FadeInFromBlack();
}

}  // namespace game
