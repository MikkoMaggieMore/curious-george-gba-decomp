// Small placed objects that react to a message and usually remove themselves:
// switches, hints, player actions, music and game-variable links.
// Hand-converted from the ROM; see src/game/actions.cpp.
#pragma once
#include "game/engine.hpp"

namespace game {

// Every class here is created by the factory with the shared signature
// Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def), takes its
// position from the level data, and keeps the level data pointer at +0x2c.
class PlacedAction : public Entity {
 public:
    PlacedAction(u16 type, const PlacedObjectDef* def)
        : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20), def_(def) {}
    void Update() override {}  // slot 3: all of these do nothing per frame

 protected:
    template <class Def> const Def* def() const { return static_cast<const Def*>(def_); }
    const PlacedObjectDef* def_;  // +0x2c
};

// Toggle (0x080245a0..): a two-state switch. Each message flips it and tells
// one target list it was switched on or off, and a control list to start or stop.
struct ToggleDef : PlacedObjectDef {
    u8 initiallyOn;        // +0x14
    u8 pad[3];
    TargetList offTargets; // +0x18 sent kMsgTrigger when switched off
    TargetList onTargets;  // +0x20 sent kMsgTrigger when switched on
    TargetList controlled; // +0x28 sent kMsgStart / kMsgStop
};
class Toggle : public PlacedAction {
 public:
    GAME_PLACED_CLASS(Toggle)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x080245a0
    Toggle(u16 type, const PlacedObjectDef* def);                                     // 0x080245bc
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x0802462c
 private:
    void Notify();  // 0x08024668
    u8 on_;         // +0x30
};

// Hint (0x08021360..): sends a message (or an alternative one) to its targets,
// optionally only once.
struct HintDef : PlacedObjectDef {
    u32 message;           // +0x14
    TargetList targets;    // +0x18
    u8  once;              // +0x20 remove after the first message
    u8  useAltMessage;     // +0x21
    u8  pad[2];
    u32 altMessage;        // +0x24
};
class Hint : public PlacedAction {
 public:
    GAME_PLACED_CLASS(Hint)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08021360
    Hint(u16 type, const PlacedObjectDef* def);                                       // 0x0802137c
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x080213d8
};

// PushAction (0x080247b0..): pushes the player once, then removes itself.
struct PushActionDef : PlacedObjectDef { u32 force; };  // +0x14
class PushAction : public PlacedAction {
 public:
    GAME_PLACED_CLASS(PushAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x080247b0
    PushAction(u16 type, const PlacedObjectDef* def);                                 // 0x080247cc
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x08024854
};

// TransformPlayerAction (0x0800d32c..): asks the player to change form. The
// player's handler is empty in this build, so this only removes itself.
struct TransformPlayerActionDef : PlacedObjectDef { u8 form; };  // +0x14
class TransformPlayerAction : public PlacedAction {
 public:
    GAME_PLACED_CLASS(TransformPlayerAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0800d32c
    TransformPlayerAction(u16 type, const PlacedObjectDef* def);                      // 0x0800d348
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x0800d3d0
};

// PlayerCutsceneAction (0x080246c8..): starts or ends a player cutscene.
struct PlayerCutsceneActionDef : PlacedObjectDef { u8 pad[8]; u32 cutscene; };  // +0x1c
class PlayerCutsceneAction : public PlacedAction {
 public:
    GAME_PLACED_CLASS(PlayerCutsceneAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x080246c8
    PlayerCutsceneAction(u16 type, const PlacedObjectDef* def);                       // 0x080246e4
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x08024744
 private:
    static constexpr u32 kEndCutscene = 9;
    s8 cutscene_;  // +0x30
};

// POG_GenerateBox (0x08021bc8..): when triggered, makes the level's placed
// objects ("POG": placed object generation) in a box round its position,
// shifted onto the view (Level::GeneratePogs), then fires its targets.
struct PogGenerateBoxDef : PlacedObjectDef {
    u16 width;             // +0x14 pixels (also used for the centre's y offset, as the ROM does)
    u16 height;            // +0x16
    u8  pad[4];
    TargetList targets;    // +0x1c
};
class POG_GenerateBox : public PlacedAction {
 public:
    GAME_PLACED_CLASS(POG_GenerateBox)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08021bc8
    POG_GenerateBox(u16 type, const PlacedObjectDef* def);                            // 0x08021be4
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x08021c30
};

// PlacedSong (0x08021cfc..): music control. Messages 0..7 choose and play a
// song; kMsgStart replays it; kMsgStop stops the music.
struct PlacedSongDef : PlacedObjectDef { u32 song; };  // +0x14
class PlacedSong : public PlacedAction {
 public:
    GAME_PLACED_CLASS(PlacedSong)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08021cfc
    PlacedSong(u16 type, const PlacedObjectDef* def);                                 // 0x08021d18
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x08021da4
 private:
    static constexpr u32 kSongCount = 8;
    u32 song_;  // +0x2c (the level data pointer is at +0x30 in this class)
};

// RespawnPosition (0x0802499c..): moves the player's respawn point here.
class RespawnPosition : public PlacedAction {
 public:
    GAME_PLACED_CLASS(RespawnPosition)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0802499c
    RespawnPosition(u16 type, const PlacedObjectDef* def);                            // 0x080249b8
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x08024a40
};

// LevelCompleteAction (0x0801f1b4..): ends the level. Message 0xfc0 selects the
// alternative ending.
class LevelCompleteAction : public PlacedAction {
 public:
    GAME_PLACED_CLASS(LevelCompleteAction)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801f1b4
    LevelCompleteAction(u16 type, const PlacedObjectDef* def);                        // 0x0801f1d0
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x0801f258
 private:
    static constexpr u32 kMsgAltEnding = 0xfc0;
    static constexpr u32 kFlagCompleted = 1u << 1;
};

// GameVariableAccessor (0x080032e4..): links a saved game variable to messages.
// Messages set the variable; changes are broadcast to the targets as the value.
struct GameVariableAccessorDef : PlacedObjectDef {
    u32 variable;          // +0x14 index into kGameVariables
    TargetList targets;    // +0x18
};
class GameVariableAccessor : public PlacedAction {
 public:
    GAME_PLACED_CLASS(GameVariableAccessor)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x080032e4
    GameVariableAccessor(u16 type, const PlacedObjectDef* def);                       // 0x08003300
    void Update() override;                                                           // 0x08003378
    void OnLevelLoaded() override { Broadcast(); }                                    // 0x0800336c
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x0800339c
 private:
    void Broadcast();  // 0x080033b8
    u32  (*get_)();        // +0x30
    void (*set_)(u32);     // +0x34
    u32  value_ = 0;       // +0x38
};

// CameraRegion's factory function (0x08000b5c) returns null: the camera reads
// these records from the level data directly and no object is created.
// ScreenReferenceBox and StartPosition have factory names but no class code.
namespace CameraRegion {
inline Entity* Create(u32, u32, u32, u32, u16, const PlacedObjectDef*) { return nullptr; }
}

}  // namespace game
