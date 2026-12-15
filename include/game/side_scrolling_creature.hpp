// SideScrollingCreature (0x0802b914..0x0802cd50): a SideScrollingObject with a
// physics body, hit points, hit boxes from its animation frames, and a push.
// Hand-converted from the ROM; see src/game/side_scrolling.cpp.
#pragma once
#include "game/physics.hpp"
#include "game/side_scrolling_object.hpp"
#include "game/player_interface.hpp"
#include "game/sound.hpp"

namespace game {

// Copies of a sprite left behind it (0x2c bytes, 0x0800bedc..0x0800c16c; see
// src/game/music.cpp). Stop() lets the copies fade; the owner deletes it when all are hidden.
class ParticleTrail {
 public:
    ParticleTrail(Sprite* source, s32 count, u16 rate);  // 0x0800bedc
    ~ParticleTrail();                                    // 0x0800bf7c
    void Update();                                       // 0x0800bfc0
    void Pause();                                        // 0x0800c0bc
    void Resume();                                       // 0x0800c110
    bool AllHidden() const {
        for (s32 i = 0; i < count_; ++i) if (!copies_[i]->hidden()) return false;
        return true;
    }
    bool stopping = false;  // +0x28
 private:
    Sprite* source_;        // +0x00
    Sprite* copies_[6];     // +0x04
    s32 count_;             // +0x1c
    u32 next_;              // +0x20
    u16 rate_, phase_;      // +0x24
};

// Bases (g++ 2.95 layout): Health at +0x38 (vptr +0x44), Attacker at +0x48,
// PlayerObserver at +0x4c (vptr +0x50), a WeakLink at +0xa8 (vptr +0xac).
class SideScrollingCreature : public SideScrollingObject {
 public:
    GAME_CLASS(SideScrollingCreature, SideScrollingObject)
    // 0x0802b934. team: creatures of one team do not hurt each other; team 2
    // hurts everyone.
    SideScrollingCreature(u8 team, u16 resource, Fixed x, Fixed y, u8 layer, u32 unused,
                          s32 maxHealth, u32 arg8c, u16 type);
    ~SideScrollingCreature() override;                     // 0x0802bafc
    void Update() override;                                // 0x0802bbe8
    void OnResume() override;                              // 0x0802c5d0
    void OnPause() override;                               // 0x0802c608
    // slot 11 0x0802c83c: where the body will be next frame (position + speed).
    void vf0B(void* out) override;

    // slot 26 0x0802c068: one of my hit boxes touches one of other's.
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;
    virtual void StepPhysics();                            // slot 28 0x0802bc4c
    virtual bool OnGround() const {                        // slot 29 0x0802cce4
        return (body_->flags & Body::kOnGround) != 0;
    }
    // slot 30 0x0802c150: one of my hit boxes touches a trigger box's (the
    // handler of creatures against class 0x02002b80); nothing by default.
    virtual void OnTouchTrigger(HitBox* mine, Entity* trigger, HitBox* theirs) {
        (void)mine; (void)trigger; (void)theirs;
    }
    virtual void Push(s32 force) {                         // slot 31 0x0802ccfc
        pushFrames_ = 6;
        pushForce_ = force;
    }
    virtual void SetFlag1(bool v) {                        // slot 32 0x0802cc90
        flags_9b_ = u8((flags_9b_ & ~2) | (v ? 2 : 0));
    }
    virtual void vf21() {}                                 // slot 33 0x0802cd1c
    virtual void PauseAttached();                          // slot 34 0x0802c640
    virtual Position vf23() const { return {0, 0}; }       // slot 35 0x0802c158
    virtual u32 vf24() const { return 0; }                 // slot 36 0x0802cd18
    virtual void TakeDamage(s32 amount);                   // slot 37 0x0802c160
    virtual u8 DirectionTo(const Position& p) const;       // slot 38 0x0802c220: 0 up .. 4 down, 2 right, 6 left
    virtual u8 DirectionToOffset(const Position& d) const {  // slot 39 0x0802c2c8
        return DirectionTo({sprite_->x() + d.x, sprite_->y() + d.y});
    }
    virtual void OnDeath() {}                              // slot 40 0x0802c310
    virtual void OnHurt() {}                               // slot 41 0x0802c314
    virtual void OnFrameEvent(const SpritePoint* ev);      // slot 42 0x0802c860

    // Through the bases.
    Health& health() { return health_; }
    Attacker& attacker() { return *activeAttacker_; }
    PlayerObserver& observer() { return observer_; }
    Body* body() const { return body_; }
    u8 team() const { return team_; }
    u8 creatureFlags() const { return flags_9b_; }

 protected:
    struct Box { s32 x, y, width, height; };  // pixels from the sprite origin

    bool TrySetBodyBox(const Box& b);          // 0x0802bd74
    void ApplyGravity(Body* b);                // 0x0802bdcc: this one's gravity on a body
    void ApplyGravity() { ApplyGravity(body_); }
    void AddBodyHitBox(u8 type);               // 0x0802bdfc
    void AddFrameHitBoxes();                   // 0x0802bf54
    void StartTrail(u32 count, u16 rate);      // 0x0802c318
    void StopTrail();                          // 0x0802c360
    void UpdateTrail();                        // 0x0802c378
    void ReadFrameBoxes();                     // 0x0802c464
    bool InWater() const;                      // 0x0802c51c: the tile 1 px above the sprite origin is type 3
    u8 TileAt(const Position& p) const;        // 0x0802c550: 1 outside the map
    void RecordSolid(HitBox* box);             // 0x0802c88c
    void ResolveSolids();                      // 0x0802c8d0
    bool OffScreen() const { return OffScreenX() || OffScreenY(); }  // 0x0802c9bc
    bool OffScreenX() const;                   // 0x0802c9e4
    bool OffScreenY() const;                   // 0x0802ca70
    void TakeHitFromPlayer();                  // 0x0802caf4 (PlayerObserver slot 10)
    void HitBy(Entity* attacker, s32 damage);  // 0x0802cb50

    // (In the ROM the owner is found from the part's fixed offset; here the
    // part keeps a pointer.)
    class HealthPart : public Health {
     public:
        HealthPart(s32 max, SideScrollingCreature* o) : Health(max), owner(o) {}
        Position OwnerPosition() const override {  // 0x0802cd0c
            return {owner->sprite_->x(), owner->sprite_->y()};
        }
        SideScrollingCreature* owner;
    };
    class Observer : public PlayerObserver {
     public:
        explicit Observer(SideScrollingCreature* o) : owner(o) {}
        void OnEvent10() override { owner->TakeHitFromPlayer(); }
        SideScrollingCreature* owner;
    };

    ObjectList attached_;          // +0x30 objects paused with this one
    HealthPart health_;            // +0x38
    Attacker attacker_;            // +0x48 (DamageTo 0x0802c154 returns 0)
    // In the ROM a subclass that deals damage installs its own vtable for the
    // Attacker part; here it points this at its own Attacker instead.
    Attacker* activeAttacker_ = &attacker_;
    Observer observer_{this};      // +0x4c
    u8  team_;                     // +0x54
    Box bodyBox_{};                // +0x58 body offset and size in use
    Box defaultBodyBox_{};         // +0x68 from frame box type 5
    Box attackBox_{};              // +0x78 from frame box type 1
    Body* body_ = nullptr;         // +0x88
    u32 arg8c_;                    // +0x8c
    ParticleTrail* trail_ = nullptr;  // +0x90
    s32 pushForce_ = 0;            // +0x94
    u8  pushFrames_ = 0;           // +0x98 counts down; clears the force at 0
    u8  gravity_ = 0x30;           // +0x99 added to the fall speed each frame (8.8)
    u8  maxFall_ = 5;              // +0x9a pixels per frame
    // +0x9b bit 0 gravity, 1 can be hurt, 2 no hit boxes, 5 (set), 6 solid
    // against body boxes, 7 has a body box in its frames.
    u8  flags_9b_ = 0x23;
    // +0x9c bit 0 cleared each frame, 1 re-run frame events, 2 / 3 pushed out
    // of a solid to the right / left (cleared each frame).
    u8  flags_9c_ = 0;
    u32 lastFrame_ = 0;            // +0xa0
    u32 unknown_a4_ = 0;           // +0xa4
    WeakLink lastAttacker_;        // +0xa8
    HitBox* solids_[6] = {};       // +0xb4
    s32 solidCount_ = 0;           // +0xcc
    SoundHandle sound_ = nullptr;  // +0xd0 a looping sound (only NPCs use it)
};

}  // namespace game
