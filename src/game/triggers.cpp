// TriggerBox and DamagePitBox, hand-converted from the ROM.
#include "game/triggers.hpp"
#include "game/collision.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------- TriggerBox
const char* const TriggerBox::kTypeName = "TriggerBox";

Entity* TriggerBox::Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<TriggerBox, 0x4c>())) TriggerBox(type, reinterpret_cast<const u32*>(savedState), def);
}

TriggerBox::TriggerBox(u16 type, const u32* savedState, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20), def_(static_cast<const TriggerBoxDef*>(def)) {
    gPersistentObjects->Register(this);
    state_ = *savedState;
    left_ = def->x;
    top_ = def->y;
    if (Shape(def) == 0) {
        width_ = def_->width;
        height_ = def_->height;
    } else if (Shape(def) == 5) {
        // Size the box from the first frame of a sprite, then drop the sprite.
        Sprite* sprite = Sprite::Create(SpriteResource(def));
        const SpriteFrame& box = sprite->CurrentFrame();
        if (box.hasHitBox) {
            const s32 offset = FromFixed(sprite->x());  // the ROM adds the same value to both axes
            left_ += box.offsetX + offset;
            top_ += box.offsetY + offset;
            width_ = box.width - 1;
            height_ = box.height - 1;
        }
        if (sprite) sprite->Release();
    }
}

TriggerBox::~TriggerBox() {
    gPersistentObjects->Unregister(this);
}

void TriggerBox::Update() {
    if (!enabled()) return;
    gCollision->AddBox(s16(left_), s16(top_), s16(left_ + width_), s16(top_ + height_), kGroupTrigger, this);
    if (!touched_ && wasTouched_) SendMessageToTargets(&def_->onLeave, this, kMsgTrigger);
    wasTouched_ = touched_;
    touched_ = 0;
}

void TriggerBox::OnCollision(Entity*) {
    if (!enabled()) return;
    touched_ = 1;
    if (!wasTouched_) SendMessageToTargets(&def_->onEnter, this, kMsgTrigger);
    SendMessageToTargets(&def_->onTouch, this, kMsgTrigger);
    if (def_->once) Destroy();
}

void TriggerBox::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStop) {
        state_ &= ~0xffu;
    } else if (msg == kMsgStart) {
        state_ = (state_ & ~0xffu) | 1;
    } else if (IsDestroyMessage(msg)) {
        Destroy();
    }
}

// ---------------------------------------------------------------- DamagePitBox
const char* const DamagePitBox::kTypeName = "DamagePitBox";

Entity* DamagePitBox::Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<DamagePitBox, 0x50>())) DamagePitBox(type, reinterpret_cast<const u32*>(savedState), def);
}

DamagePitBox::DamagePitBox(u16 type, const u32* savedState, const PlacedObjectDef* def)
    : TriggerBox(type, savedState, def), alwaysDamage_(def_->alwaysDamage) {}

void DamagePitBox::OnCollision(Entity* other) {
    bool damage = alwaysDamage_ != 0;
    if (!wasTouched_ && gPlayerInterface != nullptr && gPlayer->fallSpeed() > kFallSpeed) damage = true;
    if (damage) gPlayer->Hurt(kDamage);
    TriggerBox::OnCollision(other);
}

}  // namespace game
