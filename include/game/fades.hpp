// Fade actions: placed objects that fade the screen palette when triggered.
// Hand-converted from the ROM (0x0801ed74..0x0801f1a8); see src/game/fades.cpp.
#pragma once
#include "game/actions.hpp"
#include "game/display.hpp"

namespace game {

// Unlike the other actions, the fades sit at (0, 0) rather than at their
// level-data position.
class FadeBase : public Entity {
 public:
    FadeBase(u16 type, const PlacedObjectDef* def) : Entity(type, 0, 0, 0x20), def_(def) {}
    void Update() override {}
 protected:
    template <class Def> const Def* def() const { return static_cast<const Def*>(def_); }
    const PlacedObjectDef* def_;  // +0x2c
};

// FadeToNormalAction: fade the screen back to normal, wait for it, fire targets.
struct FadeToNormalDef : PlacedObjectDef {
    u8 frames;             // +0x14
    u8 pad[3];
    TargetList targets;    // +0x18
};
class FadeToNormalAction : public FadeBase {
 public:
    GAME_PLACED_CLASS(FadeToNormalAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // (no factory entry found)
    FadeToNormalAction(u16 type, const PlacedObjectDef* def) : FadeBase(type, def) {}  // 0x0801f118
    void HandleMessage(Entity* sender, u32 msg) override;                              // 0x0801f160
};

// FadeToColourAction: fade the screen to a colour, wait for it, fire targets.
// The colour channels are spread over the record (red after the target list).
struct FadeToColourDef : PlacedObjectDef {
    u8 blue;               // +0x14
    u8 frames;             // +0x15
    u8 green;              // +0x16
    u8 pad;
    TargetList targets;    // +0x18
    u8 red;                // +0x20
};
class FadeToColourAction : public FadeBase {
 public:
    GAME_PLACED_CLASS(FadeToColourAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801f018
    FadeToColourAction(u16 type, const PlacedObjectDef* def) : FadeBase(type, def) {}  // 0x0801f034
    void HandleMessage(Entity* sender, u32 msg) override;                              // 0x0801f07c
};

// FadeAction: a fade that runs alongside the game (it does not wait). The first
// message starts it, later ones reverse it, kMsgStop cancels it; when the fade
// finishes the targets are fired once.
struct FadeActionDef : PlacedObjectDef {
    u8  blue, green, red;  // +0x14, +0x15, +0x16
    u8  pad;
    u32 frames;            // +0x18
    u32 amount;            // +0x1c how far to fade: 0x100 = all the way
    TargetList targets;    // +0x20 fired when the fade finishes
    u32 fromResource;      // +0x28 sprite resource whose palette fadeFrom fades to
    u8  fadeFrom;          // +0x2c
};
class FadeAction : public FadeBase {
 public:
    GAME_PLACED_CLASS(FadeAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801ed94
    FadeAction(u16 type, const PlacedObjectDef* def) : FadeBase(type, def) {}  // 0x0801edb0
    ~FadeAction() override { ReleaseTask(); }                                  // 0x0801ee08
    void Update() override;                                                    // 0x0801eeb4
    void OnPause() override { task_->set_paused(true); }                       // 0x0801efc4
    void OnResume() override { task_->set_paused(false); }                     // 0x0801efcc
    void HandleMessage(Entity* sender, u32 msg) override;                      // 0x0801ee38
 private:
    void Reverse(u32 frames);                    // 0x0801eef4
    void Start(u32 frames, u32 colour, s32 to);  // 0x0801ef04
    void EnsureTask();                           // 0x0801ef5c
    void ReleaseTask();                          // 0x0801ef90
    u8 started_ = 0;                // +0x30
    u8 notified_ = 0;               // +0x31
    PaletteFadeTask* task_ = nullptr;  // +0x34
};

// PlacedAreaFade (0x08020a9c..0x08020cac, 0x34 bytes): while the player's
// sprite is inside its rectangle, blends the screen layers one step a frame
// towards full; once the player leaves, back to none. All area fades share
// one blend level.
struct PlacedAreaFadeDef : PlacedObjectDef {
    u16 width;   // +0x14 pixels
    u16 height;  // +0x16 pixels
};
class PlacedAreaFade : public Entity {
 public:
    GAME_PLACED_CLASS(PlacedAreaFade)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08020abc ("AreaFade")
    PlacedAreaFade(u16 type, const PlacedObjectDef* def);                           // 0x08020ad8
    void Update() override;                                                         // 0x08020b5c
    void HandleMessage(Entity* sender, u32 msg) override;                           // 0x08020b34
    static void ResetLevel() { level_ = 0; }                                        // 0x08020c84
    static u32 Level() { return level_; }                                           // 0x08020c78

 private:
    void StepBlend();  // 0x08020bf0

    static u32 level_;  // 0x030020cc: 0 (none) .. 16 (full)

    bool fadingIn_ = false;     // +0x2c
    bool active_ = false;       // +0x2d
    bool inside_ = false;       // +0x2e this frame
    bool wasInside_ = false;    // +0x2f last frame (kept, never read)
    const PlacedAreaFadeDef* def_;  // +0x30
};

}  // namespace game
