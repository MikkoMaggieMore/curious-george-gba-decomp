// World-map objects: the walker that moves between stones (no type name in
// the ROM) and UIMapSteppingStone, one stone per level or path dot.
// Hand-converted from the ROM; see src/game/world_map.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/physics.hpp"       // WeakLink
#include "game/placed_timer.hpp"  // Countdown
#include "game/sprite.hpp"
#include "game/world.hpp"

namespace game {

class UIMapSteppingStone;

// The walker (0x08015f1c..0x08016304, vtable 0x02000d90, 0x34 bytes). Created by
// the stone of the current level; walks toward its target stone at 2 px a
// frame and sets the stone's arrived_ flag when it gets there. The camera is
// made with it and follows it. Hand-converted in src/game/map_cursor.cpp.
class MapCursor : public EngineListObject {
 public:
    MapCursor(UIMapSteppingStone* target);  // 0x08015f1c: priority 0x80, sprite 0x6e
    ~MapCursor() override;                  // 0x08016020: clears gMapCursor
    void Update() override;                 // 0x080160a8: walk 2 px a frame toward the target
    virtual void AttachCamera();            // slot 12 0x0801600c: the camera follows it
    void SetTarget(UIMapSteppingStone* s);  // 0x08016244: walk to another stone

    // Which way the walker last left a stone. Path dots pass it on.
    void set_leftForward(bool v) { leftForward_ = v; }  // 0x080162b0
    void set_leftBack(bool v) { leftBack_ = v; }        // 0x080162a8
    void set_leftAlt(bool v) { leftAlt_ = v; }          // 0x080162b8
    bool leftForward() const { return leftForward_; }
    bool leftBack() const { return leftBack_; }
    bool leftAlt() const { return leftAlt_; }
    void SetWaiting(bool v) {  // 0x080162c0: held while a stone appears
        if (!v) settle_ = 10;
        waiting_ = v;
    }
    bool IsBusy() const { return waiting_ || settle_ != 0; }  // 0x080162dc
    void GetPosition(Entity::Position* out) const {         // 0x080162f8
        out->x = sprite_->x();
        out->y = sprite_->y();
    }
    // Slot 11 is GetPosition: the camera target reads the point through it.
    void vf0B(void* out) override { GetPosition(static_cast<Entity::Position*>(out)); }

 private:
    Sprite* sprite_;                   // +0x1c
    WeakLink target_;                  // +0x20 (vptr +0x24, vtable 0x02000e00) the stone it walks to
    s32 settle_ = 10;                  // +0x2c frames before input is taken
    bool leftForward_ = false;         // +0x30
    bool leftBack_ = false;            // +0x31
    bool leftAlt_ = false;             // +0x32
    bool waiting_ = false;             // +0x33
};
// 0x08016304: the centre of the view.
inline void GetCameraCentre(Entity::Position* out) { out->x = gCamera->x; out->y = gCamera->y; }

// A listener on the world map (list 0x03002074). Only slot 3 is used here.
extern MapCursor* gMapCursor;  // 0x03002078, null when there is none
inline MapCursor* GetOrCreateMapCursor(UIMapSteppingStone* target) {
    if (!gMapCursor) gMapCursor = new (PoolAlloc(0x34)) MapCursor(target);
    return gMapCursor;
}


// A short-lived sprite effect (splash, dust, bubbles, map stamps), moved by
// the sprite engine from the speed in its OAM entry. See src/game/effects.cpp.
struct EffectDesc {
    u32 resource;
    u32 animation;
    u32 layer;        // SpriteOam::layer
    u32 layerIndex;   // SpriteOam::layerIndex
    u32 priority;
    Fixed x, y;
    Fixed vx, vy;     // pixels per frame, 24.8
    u32 drag;         // speed multiplier per frame, 0x100 = none
    u32 lifetime;     // frames (13 bits); 0 = no limit
    u8  gravity;      // +0x2c vy grows by 0x3c each frame
    u8  flag40;       // +0x2d sets Sprite::kFlag40 on its OAM entry
    u8  endWithAnimation;  // +0x2e freed when its animation finishes
    u8  flag20;       // +0x2f sets OAM flag 0x20 (meaning not recovered)
};

// The pool of up to 32 effects (0x284 bytes at 0x03002064), stepped each frame.
class EffectPool {
 public:
    static void Create();   // 0x0800c16c
    static void Destroy();  // 0x0800c188
    EffectPool();           // 0x0800c1a8
    ~EffectPool() { Clear(); }  // 0x0800c21c
    u32  Spawn(const EffectDesc& desc);  // 0x0800c23c: slot index, 32 when full
    void Update();                       // 0x0800c3d8
    void MoveTo(u32 slot, const Entity::Position& p);  // 0x0800c618
    void Clear();                        // 0x0800c658: free all 32 effects

 private:
    struct Slot {
        u16 lifetime : 13;
        u16 endWithAnimation : 1;
        u16 gravity : 1;
        u16 active : 1;
        u8  pad_02[2];
        Fixed vx, vy;      // +0x04
        u32 drag;          // +0x0c
        SpriteOam* oam;    // +0x10
    };
    void Step(u32 slot);   // 0x0800c438
    void Free(u32 slot);   // 0x0800c5e4

    Slot slots_[32];
    u8 count_;             // +0x280
};
extern EffectPool* gEffects;  // 0x03002064

// A sprite that plays an animation for a while, then its end animation, and
// removes itself when that finishes (0x70 bytes, vtable 0x020007b4, no type
// name; constructor 0x0800c82c, which nothing in the ROM calls directly).
class TimedSprite : public Entity {
 public:
    TimedSprite(const u32& resource, const Fixed& x, const Fixed& y, u8 layer, u8 priority,
                u8 arg6, u8 arg7, const u32& animation, const u32& endAnimation,
                const u32& frames);                             // 0x0800c82c
    ~TimedSprite() override;                                    // 0x0800c958
    void Update() override { sm_.Update(this); }                // 0x0800c998
    const char* GetStateName() const override { return sm_.name(); }  // 0x0800cbcc

 private:
    void AliveState_Enter() {}     // 0x0800c9fc
    void AliveState_Update();      // 0x0800ca00
    void AliveState_Exit() {}      // 0x0800cb8c
    void DeadState_Enter() { sprite_->RestartAnimation(u8(endAnimation_)); }  // 0x0800cb90
    void DeadState_Update();       // 0x0800cba0
    void DeadState_Exit() {}       // 0x0800cbc8

    using SM = StateMachine<TimedSprite>;
    static const SM::State kAliveState;  // records at 0x0806af10
    static const SM::State kDeadState;

    SM sm_;                       // +0x2c
    Countdown clock_;             // +0x60 (only .remaining is used)
    Sprite* sprite_ = nullptr;    // +0x68
    u32 endAnimation_;            // +0x6c
};

struct UIMapSteppingStoneDef : PlacedObjectDef {
    TargetList onAltPath;   // +0x14 kMsgMapForward / kMsgMapReveal: the gated side path
    u8  required;           // +0x1c finished levels needed for the side path (gates: to open)
    u8  pad1d[3];
    u16 altKey;             // +0x20 takes the side path
    u8  pad22[2];
    u16 forwardKey;         // +0x24 walks on (only once the level has been played)
    u8  pad26[2];
    u16 backKey;            // +0x28 walks back
    u8  pad2a[2];
    u8  isGate;             // +0x2c opens once enough levels are finished
    u8  isLevel;            // +0x2d a level entrance (0 = a path dot)
    u8  pad2e[2];
    TargetList onEnter;     // +0x30 kMsgTrigger when A is pressed on it
    u8  level;              // +0x38 save-data level index (0-13)
    u8  pad39[3];
    TargetList onShown;     // +0x3c kMsgShown then 0/1, kMsgHidden
    TargetList onBack;      // +0x44 kMsgMapBack
    TargetList onNext;      // +0x4c kMsgMapAppear / kMsgMapReveal / kMsgMapForward
};

class UIMapSteppingStone : public Entity {
 public:
    GAME_PLACED_CLASS(UIMapSteppingStone)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08016390
    UIMapSteppingStone(u16 type, const PlacedObjectDef* def);                        // 0x080163ac
    ~UIMapSteppingStone() override;                                                  // 0x080164a8
    void Update() override;                                                          // 0x08016cd0
    const char* GetStateName() const override { return sm_.name(); }                 // 0x080179e4
    void HandleMessage(Entity* sender, u32 msg) override;                            // 0x08017154

    // Where the walker stands on this stone (0x080175b4).
    Fixed standX() const { return ToFixed(def_->x); }
    Fixed standY() const { return ToFixed(def_->y); }
    void set_arrived(bool v) { arrived_ = v; }

 private:
    bool IsOnScreen() const;  // 0x080176c0
    void ShowLevelMark();     // 0x080175c4

    void StartupState_Enter() {}       // 0x08017754
    void StartupState_Update();        // 0x08017758 -> 0x080164e8
    void StartupState_Exit() {}        // 0x08017764
    void InactiveState_Enter();        // 0x08017768
    void InactiveState_Update() {}     // 0x08017798
    void InactiveState_Exit() {}       // 0x0801779c
    void AppearingState_Enter();       // 0x080177a0
    void AppearingState_Update();      // 0x080177dc
    void AppearingState_Exit();        // 0x08017920
    void ActiveState_Enter();          // 0x08017954
    void ActiveState_Update();         // 0x0801798c
    void ActiveState_Exit() {}         // 0x080179d8

    void ShowAndActivate(u32 shownValue);

    using SM = StateMachine<UIMapSteppingStone>;
    static const SM::State kStartupState, kInactiveState, kAppearingState, kActiveState;

    SM sm_;                              // +0x2c
    const UIMapSteppingStoneDef* def_;   // +0x60
    Sprite* sprite_;                     // +0x64
    bool arrived_ = false;               // +0x68 the walker stands here
    u32 markState_ = 0;                  // +0x6c level state the mark was drawn for
};

}  // namespace game
