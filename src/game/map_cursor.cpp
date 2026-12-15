// The world-map walker (0x08015f1c..0x08016304). Hand-converted from the ROM.
#include "game/world_map.hpp"
#include "game/physics.hpp"

namespace game {

namespace {
constexpr u16 kWalkerSprite = 0x6e;
constexpr Fixed kArriveDistance = 0x219;  // a little over 2 px
constexpr Fixed kStep = 0x200;            // 2 px a frame
}  // namespace

MapCursor* gMapCursor = nullptr;

MapCursor::MapCursor(UIMapSteppingStone* target) : EngineListObject(0x80) {
    target_.Set(target);
    sprite_ = Sprite::Create(kWalkerSprite, target->standX(), target->standY());
    SpriteOam* oam = sprite_->oam();
    oam->layerIndex = 0;
    oam->layer = 0;
    oam->flags &= ~Sprite::kFlag20;
    oam->priority = 0;
    oam->control &= ~Sprite::kStopped;
    Camera::Create();
    gCamera->Init(0, target->standX(), target->standY());
}

MapCursor::~MapCursor() {
    gCamera->ReleaseTarget();
    Camera::Destroy();
    gMapCursor = nullptr;
    if (sprite_) sprite_->Release();
    target_.Set(nullptr);
}

// The ROM hands the walker to 0x080012b8 as if it were an entity: the camera
// target only uses its child list and slot 11 (GetPosition), which it has.
void MapCursor::AttachCamera() { gCamera->Follow(reinterpret_cast<Entity*>(this)); }

void MapCursor::Update() {
    auto* target = static_cast<UIMapSteppingStone*>(target_.target);
    if (!target) {  // the stone went away
        Kill();
        gMapCursor = nullptr;
        return;
    }
    if (settle_ != 0) --settle_;

    Entity::Position d = {target->standX() - sprite_->x(), target->standY() - sprite_->y()};
    if (VectorLength(&d) < kArriveDistance) {
        target->set_arrived(true);
        sprite_->SetFixedPosition(target->standX(), target->standY());
    } else {
        NormalizeVector(&d);
        // 64-bit multiply by the step, back to 24.8 (0x08067ac4 is __muldi3).
        const Fixed stepX = Fixed((s64(d.x) * kStep) >> 8);
        const Fixed stepY = Fixed((s64(d.y) * kStep) >> 8);
        sprite_->SetFixedPosition(sprite_->x() + stepX, sprite_->y() + stepY);
        // Face the way it walks.
        SpriteOam* oam = sprite_->oam();
        oam->flags &= ~Sprite::kFlipped;
        if (d.x < 1) oam->flags |= Sprite::kFlipped;
    }
    gCamera->Update();
    gEffects->Update();
}

void MapCursor::SetTarget(UIMapSteppingStone* s) { target_.Set(s); }

}  // namespace game
