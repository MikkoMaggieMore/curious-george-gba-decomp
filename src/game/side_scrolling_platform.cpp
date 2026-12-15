// SideScrollingPlatform, hand-converted from the ROM.
#include "game/side_scrolling_platform.hpp"
#include "game/display.hpp"

namespace game {

const char* const SideScrollingPlatform::kTypeName = "SideScrollingPlatform";

using Platform = SideScrollingPlatform;
const Platform::SM::State Platform::kMovingState = {
    &Platform::MovingState_Enter, &Platform::MovingState_Update, &Platform::MovingState_Exit, "MovingState"};
const Platform::SM::State Platform::kChangeDirectionState = {
    &Platform::ChangeDirectionState_Enter, &Platform::ChangeDirectionState_Update,
    &Platform::ChangeDirectionState_Exit, "ChangeDirectionState"};

Entity* Platform::Create(u32, u32, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Platform, 0x84>())) Platform(def->sprite, ToFixed(def->x), ToFixed(def->y), u8(layer), type,
                                          savedState, static_cast<const PlatformDef*>(def));
}

Platform::SideScrollingPlatform(u16 resource, Fixed x, Fixed y, u8 layer, u16 type, u32 savedState,
                                const PlatformDef* def)
    : SideScrollingObject(resource, x, y, layer, savedState, type), def_(def) {
    ReadBox();
    body_ = gPhysics->CreateBody(x + ToFixed(boxX_), y + ToFixed(boxY_), u8(boxWidth_), u8(boxHeight_), layer);
    body_->flags |= Body::kSolid;
    body_->flags &= ~Body::kHitsBodies;
    body_->flags |= Body::kGhost;
    body_->mass = 0x40000000;
    if (def_->directions == 0) {
        body_->vx = s16(-def_->speedX);
        body_->vy = s16(-def_->speedY);
    } else {
        SetSpeeds(def_->directions);
        turn_ = 0;
    }
    flags_ |= kFlagActive;
    sm_.Start(this, kMovingState);
}

Platform::~SideScrollingPlatform() {
    gPhysics->DestroyBody(body_);
    body_ = nullptr;
}

// Left wins over right and up over down; a missing axis keeps its speed.
void Platform::SetSpeeds(u32 directions) {
    if (directions & kLeft) body_->vx = s16(-def_->speedX);
    else if (directions & kRight) body_->vx = s16(def_->speedX);
    if (directions & kUp) body_->vy = s16(-def_->speedY);
    else if (directions & kDown) body_->vy = s16(def_->speedY);
}

// The physics world moves the body; the sprite follows it.
void Platform::Update() {
    sm_.Update(this);
    if (!IsDead()) AddHitBox();
    sprite_->SetFixedPosition(body_->x - ToFixed(boxX_), body_->y - ToFixed(boxY_));
    SideScrollingObject::Update();
}

void Platform::ReadBox() {
    const SpriteFrame& f = sprite_->CurrentFrame();
    // The last box of type 2 on the frame.
    const SpriteBox* rec = f.boxes();
    for (s32 i = f.boxCount(); i != 0; --i, ++rec) {
        if (rec->type == 2) {
            boxX_ = rec->x;
            boxY_ = rec->y;
            boxWidth_ = rec->width;
            boxHeight_ = rec->height;
        }
    }
}

void Platform::AddHitBox() {
    HitBox* b = gCollision->NewBox();
    b->left = s16(boxX_ + (sprite_->x() >> 8));
    b->right = s16(b->left + boxWidth_);
    b->top = s16(boxY_ + (sprite_->y() >> 8));
    b->bottom = s16(b->top + boxHeight_);
    gCollision->Commit(this, kStandBox, CollisionManager::kPlatformTag);
}

u8 Platform::TileAt(const Entity::Position& p) const {
    const u8* map = *reinterpret_cast<const u8* const*>(gDisplay->map.layers[sprite_->oam()->layerIndex]);
    const Fixed w = map[0] * 0x2000, h = map[1] * 0x2000;  // in 32-pixel blocks
    if (p.x < 0 || p.x >= w || p.y < 0 || p.y >= h) return 1;
    return gDisplay->TileAttribute(p.x, p.y);
}

// Test the leading edge in each direction of travel. (The horizontal test
// uses the sprite's top, the vertical one its left: not the box's.)
void Platform::CheckTurnMarkers() {
    const s16 vx = body_->vx, vy = body_->vy;
    const Fixed sx = sprite_->x(), sy = sprite_->y();
    if (vx < 0) {
        if (TileAt({sx + ToFixed(boxX_), sy}) == kTurnX) turn_ |= kRight;
    } else if (vx > 0) {
        if (TileAt({sx + ToFixed(s32(boxWidth_) + boxX_), sy}) == kTurnX) turn_ |= kLeft;
    }
    if (vy < 0) {
        if (TileAt({sx, sy + ToFixed(boxY_)}) == kTurnY) turn_ |= kDown;
    } else if (vy > 0) {
        if (TileAt({sx, sy + ToFixed(s32(boxHeight_) + boxY_)}) == kTurnY) turn_ |= kUp;
    }
}

void Platform::MovingState_Update() {
    CheckTurnMarkers();
    if (turn_ != 0) sm_.Change(this, kChangeDirectionState);
}

void Platform::ChangeDirectionState_Enter() {
    pause_ = kTurnPause;
    if (turn_ & (kLeft | kRight)) body_->vx = 0;
    if (turn_ & (kUp | kDown)) body_->vy = 0;
}

// Stops for the pause, sets off the other way on its last frame, then moves on.
void Platform::ChangeDirectionState_Update() {
    if (pause_ == 1) {
        SetSpeeds(turn_);
        turn_ = 0;
    }
    if (pause_ < 1 && turn_ == 0) sm_.Change(this, kMovingState);
    else --pause_;
}

}  // namespace game
