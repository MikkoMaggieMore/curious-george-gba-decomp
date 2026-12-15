// Palette and layer animation objects. Hand-converted from the ROM; see src/game/anim.cpp.
#pragma once
#include "game/fades.hpp"
#include "game/sprite.hpp"

namespace game {

// PalCycleAction (0x0801f42c..): when triggered, starts cycling a range of
// palette entries. Paused with the game.
struct PalCycleActionDef : PlacedObjectDef {
    u8  count;        // +0x14 colours cycled (from entry 1)
    u8  paletteRow;   // +0x15 16-colour background palette
    u8  pad[2];
    u32 period;       // +0x18 frames per step
};
class PalCycleAction : public FadeBase {
 public:
    GAME_PLACED_CLASS(PalCycleAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801f44c
    PalCycleAction(u16 type, const PlacedObjectDef* def) : FadeBase(type, def) {}      // 0x0801f468
    ~PalCycleAction() override { ReleaseTask(); }                                      // 0x0801f4b4
    void HandleMessage(Entity* sender, u32 msg) override;                              // 0x0801f4e4
    void OnResume() override { task_->set_paused(false); }                             // 0x0801f58c
    void OnPause() override { task_->set_paused(true); }                               // 0x0801f594
 private:
    void Start(u32 period, u32 row, u32 count);  // 0x0801f4fc
    void EnsureTask();                            // 0x0801f524
    void ReleaseTask();                           // 0x0801f558
    PaletteCycleTask* task_ = nullptr;            // +0x30
};

// MultilayerMatrixAnim (0x0802794c..): up to three animation layers of 12
// bytes each. It has no factory entry and its update and message handlers are
// empty, so it appears to be unused in this build.
class MultilayerMatrixAnim : public Entity {
 public:
    GAME_PLACED_CLASS(MultilayerMatrixAnim)
    MultilayerMatrixAnim(Fixed x, Fixed y, u16 type);   // 0x0802796c
    ~MultilayerMatrixAnim() override;                   // 0x080279b0
    bool AddLayer(u32 index);                           // 0x080279f4
    void Update() override {}                           // 0x08027b00
    void HandleMessage(Entity*, u32) override {}        // 0x08027a18
 private:
    struct Layer { u32 a = 0, b = 0, c = 0; };
    Layer* layers_[3] = {};  // +0x2c
};

// PlacedAnimation (0x0802019c..0x08020a98, 0x7c bytes): an animated sprite
// placed in the level, driven by messages. Its playing state survives level
// reloads. Messages:
//   kMsgTrigger    nothing
//   0xfa6          replay the previous animation
//   0xfa7 / 0xfa8  set / clear sprite flag 0x40
//   kMsgShown      show (and restart, if it hides when done)  -> onShown
//   kMsgHidden     hide                                       -> onHidden
//   0xfb3 / 0xfb4  hold / release the animation               -> onHold / onRelease
//   0xfb5 / 0xfb6  stop / resume
//   0xfc5          rewind to frame 0                          -> onRelease
//   0xfdd          jump to a random frame
//   0xfe2          jump to the last frame
//   0xfe3          toggle the flip
//   0xfe5          play the next animation
//   destroy        remove it
//   anything else  play animation (msg & 0xff)
// The reports carry (animation << 16 | frame) as the message.
struct PlacedAnimationDef : PlacedObjectDef {
    u8 flipped;            // +0x14
    u8 pad15;
    u8 followLayerScroll;  // +0x16 move with the background layer
    u8 initialAnimation;   // +0x17
    u8 visible;            // +0x18
    u8 layer;              // +0x19 0xff: the header's layer, with that layer's priority
    u8 playing;            // +0x1a
    u8 hideWhenDone;       // +0x1b
    u8 sprite1c;           // +0x1c passed to the sprite inverted (meaning not recovered)
    u8 sprite1d;           // +0x1d passed to the sprite (meaning not recovered)
    u8 flag40;             // +0x1e sprite flag 0x40
    u8 pad1f;
    TargetList onHold;     // +0x20
    TargetList onRelease;  // +0x28
    TargetList onStart;    // +0x30
    TargetList onFinished; // +0x38 kMsgTrigger, every frame while finished
    TargetList onHidden;   // +0x40 kMsgTrigger
    TargetList onShown;    // +0x48 kMsgTrigger
};

class PlacedAnimation : public Entity {
 public:
    // What it saves (8 bytes at +0x74).
    struct State {
        u8 playing;     // +0x74
        u8 restart;     // +0x75 re-enter the playing state next frame
        u8 flipped;     // +0x76
        u8 animation;   // +0x77
        u8 previous;    // +0x78
        u8 pad[3];
    };

    GAME_PLACED_CLASS(PlacedAnimation)
    static Entity* Create(u32 x, u32 y, u32, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x080201e0
    PlacedAnimation(Fixed x, Fixed y, u16 type, const State* saved, const PlacedObjectDef* def);     // 0x08020218
    ~PlacedAnimation() override;                                                                    // 0x080203a0
    void Update() override;                                                                         // 0x080203f0
    const char* GetStateName() const override { return sm_.name(); }                                // 0x08020a80
    void OnLevelLoaded() override { sm_.Start(this, kPlayingSequenceState); }                       // 0x08020364
    void HandleMessage(Entity* sender, u32 msg) override;                                           // 0x080204f8
    void SaveState(u32* out) const override { *reinterpret_cast<State*>(out) = state_; }            // 0x080201bc
    static u32 SavedStateSize() { return sizeof(State); }                                           // 0x080201c8
    static void DefaultState(const PlacedObjectDef* def, State* out);                               // 0x080201cc

 private:
    void Play(u8 animation);  // 0x08020a24
    void Report(const TargetList* list) {  // 0x0802081c
        SendMessageToTargets(list, this, u32(sprite_->Animation()) << 16 | sprite_->Frame());
    }
    void SetFlipped(bool flipped);
    void Hide() { sprite_->SetHidden(true); }

    void PlayingSequenceState_Enter();    // 0x08020838
    void PlayingSequenceState_Update();   // 0x080208a0
    void PlayingSequenceState_Exit() {}   // 0x08020a20

    using SM = StateMachine<PlacedAnimation>;
    static const SM::State kPlayingSequenceState;

    SM sm_;                               // +0x2c
    const PlacedAnimationDef* def_;       // +0x60
    Sprite* sprite_ = nullptr;            // +0x64
    Fixed layerX_ = 0, layerY_ = 0;       // +0x68 the layer's scroll last frame
    bool layerKnown_ = false;             // +0x70
    State state_;                         // +0x74
};

}  // namespace game
