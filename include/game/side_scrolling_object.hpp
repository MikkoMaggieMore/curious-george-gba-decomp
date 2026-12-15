// SideScrollingObject (0x0802e6ac..0x0802e970): base of everything that moves
// in the side-scrolling levels. Its position is its sprite's position.
// Hand-converted from the ROM; see src/game/side_scrolling.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/sprite.hpp"

namespace game {

struct HitBox;
class SideScrollingCreature;

class SideScrollingObject : public Entity {
 public:
    GAME_CLASS(SideScrollingObject, Entity)
    // 0x0802e6cc. The Entity part keeps x = y = 0: the sprite holds the position.
    SideScrollingObject(u16 resource, Fixed x, Fixed y, u8 layer, u32 unused, u16 type);
    ~SideScrollingObject() override;                      // 0x0802e774
    void Update() override { sprite_->Step(); }           // 0x0802e7c8
    void OnResume() override {                            // 0x0802e8a0
        if (sprite_) sprite_->Unhold();
    }
    void OnPause() override {                             // 0x0802e8c8
        if (sprite_) sprite_->Hold();
    }
    void SetX(Fixed x) override { sprite_->SetFixedX(x); }          // 0x0802e7d8
    Fixed GetX() const override { return sprite_->x(); }            // 0x0802e7e8
    void SetY(Fixed y) override { sprite_->SetFixedY(y); }          // 0x0802e7f0
    Fixed GetY() const override { return sprite_->y(); }            // 0x0802e800
    Position GetPosition() const override { return {sprite_->x(), sprite_->y()}; }  // 0x0802e808
    void SetPosition(const Position& p) override { sprite_->SetFixedPosition(p.x, p.y); }  // 0x0802e814

    // slot 26 0x0802e7d4: one of my hit boxes touches one of other's.
    virtual void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) {
        (void)mine; (void)other; (void)theirs;
    }
    // slot 27 0x0802e8e8: the sprite is not flipped (inferred: facing right).
    virtual bool FacingRight() const { return !(sprite_->oam()->flags & Sprite::kFlipped); }

    Sprite* sprite() const { return sprite_; }

 protected:
    Sprite* sprite_ = nullptr;  // +0x2c
};

}  // namespace game
