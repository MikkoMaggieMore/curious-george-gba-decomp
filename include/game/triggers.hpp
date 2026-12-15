// TriggerBox and DamagePitBox: invisible areas that fire messages when touched.
// Hand-converted from the ROM; see src/game/triggers.cpp.
#pragma once
#include "game/actions.hpp"

namespace game {

struct TriggerBoxDef : PlacedObjectDef {
    // header: +0x04 shape (0 = rectangle from width/height, 5 = a sprite's hit box)
    //         +0x0a sprite resource for shape 5
    u16 width;               // +0x14
    u16 height;              // +0x16
    u8  pad[4];
    u8  initiallyEnabled;    // +0x1c default saved state
    u8  alwaysDamage;        // +0x1d DamagePitBox only
    u8  pad2[10];
    TargetList onTouch;      // +0x28 every frame something touches it
    TargetList onEnter;      // +0x30
    TargetList onLeave;      // +0x38
    u8  once;                // +0x40 remove after the first touch
};
inline u8 Shape(const PlacedObjectDef* d) { return d->shape; }
inline u16 SpriteResource(const PlacedObjectDef* d) { return d->sprite; }

// TriggerBox (0x080251e4..). kMsgStart/kMsgStop enable/disable it; the enabled
// flag is saved with the persistent objects.
class TriggerBox : public Entity {
 public:
    GAME_PLACED_CLASS(TriggerBox)
    static Entity* Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x08025218
    TriggerBox(u16 type, const u32* savedState, const PlacedObjectDef* def);                    // 0x08025238
    ~TriggerBox() override;                                                                    // 0x08025388
    void Update() override;                                                                    // 0x080253c0
    void HandleMessage(Entity* sender, u32 msg) override;                                      // 0x08025540
    void SaveState(u32* out) const override { *out = state_; }                                 // 0x08025204
    virtual void OnCollision(Entity* other);                                                   // slot 26 0x08025484
    static u32 SavedStateSize() { return 4; }                                                  // 0x0802520c
    static void DefaultState(const PlacedObjectDef* def, u8* out) {                            // 0x08025210
        *out = static_cast<const TriggerBoxDef*>(def)->initiallyEnabled;
    }

 protected:
    bool enabled() const { return u8(state_) != 0; }
    const TriggerBoxDef* def_;    // +0x44
    u8  wasTouched_ = 0;          // +0x2c
    u8  touched_ = 0;             // +0x40
    s32 left_, top_;              // +0x30, +0x34 pixels
    s32 width_ = 0, height_ = 0;  // +0x38, +0x3c
    u32 state_;                   // +0x48 low byte: enabled
};

// DamagePitBox (0x08000b60..): a trigger box that also hurts the player, either
// always or only when George falls into it fast enough.
class DamagePitBox : public TriggerBox {
 public:
    GAME_PLACED_CLASS(DamagePitBox)
    static Entity* Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x08000bd0
    DamagePitBox(u16 type, const u32* savedState, const PlacedObjectDef* def);                  // 0x08000b80
    void OnCollision(Entity* other) override;                                                  // 0x08000bfc
 private:
    static constexpr s16 kFallSpeed = 0x100;  // 1 pixel per frame, 8.8 fixed point
    static constexpr u32 kDamage = 0x1e00;
    u8 alwaysDamage_;  // +0x4c
};

}  // namespace game
