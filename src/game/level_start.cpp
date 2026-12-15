// The level's start point and bounds, and the slowdown indicator.
// Hand-converted from the ROM (0x0800a6e4..0x0800aa1c).
#include "game/engine.hpp"
#include "game/sprite.hpp"
#include "game/world.hpp"

namespace game {

LevelStart gLevelStart;
u16 gLevelLeft = 0xffff, gLevelTop = 0xffff, gLevelRight = 0xffff, gLevelBottom = 0xffff;

void ResetLevelBounds() {
    gLevelLeft = gLevelTop = gLevelRight = gLevelBottom = 0xffff;
}

void SetLevelBoundsIfUnset(u16 left, u16 top, u16 right, u16 bottom) {
    if (gLevelLeft == 0xffff) gLevelLeft = left;
    if (gLevelTop == 0xffff) gLevelTop = top;
    if (gLevelRight == 0xffff) gLevelRight = right;
    if (gLevelBottom == 0xffff) gLevelBottom = bottom;
}

void KeepStartValue15() { gLevelStart.keepValue15 = 1; }

void ResetLevelStart() {
    gLevelStart.unknown_0 = 0;
    gLevelStart.x = 0;
    gLevelStart.y = 0;
    gLevelStart.layer = 0;
    gLevelStart.found = 0;
    gLevelStart.value16 = 0;
    gLevelStart.value14 = 0;
    gLevelStart.flag17 = 1;
    if (gLevelStart.keepValue15) gLevelStart.value15 = 0;
}

// StartPosition's level data (it has no object, only this load function).
struct StartPositionDef : PlacedObjectDef {
    u8 value14, value15, value16, flag17;  // +0x14
};

void LoadStartPosition(const PlacedObjectDef* d, void*) {
    const StartPositionDef* def = static_cast<const StartPositionDef*>(d);
    gLevelStart.found = 1;
    gLevelStart.x = def->x;
    gLevelStart.y = def->y;
    gLevelStart.layer = def->layer;
    gLevelStart.value16 = def->value16;
    gLevelStart.value14 = def->value14;
    gLevelStart.flag17 = def->flag17;
    if (gLevelStart.keepValue15) gLevelStart.value15 = def->value15;
    gLevelStart.keepValue15 = 0;
}

// ---------------------------------------------------------------- SlowdownIndicator
// A debug object (vtable 0x02000690; its constructor is not in the retail
// code): shows sprite 0x7c at (32, 32) for 8 frames after a frame ran late.

FramePacer* gFramePacer = nullptr;  // constructor 0x0801e478 (in the class)
void FramePacer::Create() { gFramePacer = new FramePacer; }
void FramePacer::Destroy() {  // the destructor is 0x0801e484
    delete gFramePacer;
    gFramePacer = nullptr;
}

class SlowdownIndicator : public EngineListObject {
 public:
    ~SlowdownIndicator() override;  // slot 2 0x0800a930
    void Update() override;         // slot 3 0x0800a97c
    void OnResume() override {      // slot 5 0x0800a9f4
        if (sprite_) sprite_->ShowCounted();
    }
    void OnPause() override {       // slot 6 0x0800aa1c
        if (sprite_) sprite_->HideCounted();
    }

 private:
    Sprite* sprite_ = nullptr;  // +0x1c
    u8 frames_ = 0;             // +0x20
};
SlowdownIndicator* gSlowdownIndicator;  // 0x03002044

SlowdownIndicator::~SlowdownIndicator() {
    if (sprite_) sprite_->Release();
    gSlowdownIndicator = nullptr;
}

void SlowdownIndicator::Update() {
    if (gFramePacer->overran) frames_ = 8;
    else if (frames_) --frames_;
    if (frames_) {
        if (!sprite_) {
            sprite_ = Sprite::Create(0x7c, 32 << 8, 32 << 8);
            sprite_->oam()->layer = 0;
        }
    } else if (sprite_) {
        sprite_->Release();
        sprite_ = nullptr;
    }
}

}  // namespace game
