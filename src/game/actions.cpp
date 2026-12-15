// Small placed action objects, hand-converted from the ROM. Each function notes
// its ROM address; the machine conversion is in src/decomp/game/<Class>.cpp.
#include "game/actions.hpp"
#include "game/display.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/world.hpp"

namespace game {

// Most of these constructors start the object paused (an inlined Pause()), so
// it does nothing until a message arrives; the destructors are the defaults.

// ---------------------------------------------------------------- Toggle
const char* const Toggle::kTypeName = "Toggle";

Entity* Toggle::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Toggle, 0x34>())) Toggle(type, def);
}

Toggle::Toggle(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    on_ = this->def<ToggleDef>()->initiallyOn;
    flags_ |= kFlagActive;
    Pause();
}

void Toggle::HandleMessage(Entity*, u32 msg) {
    // Only 0xfba..0xfbb remove it; every other message flips it.
    if (IsDestroyMessage(msg)) {
        Destroy();
        return;
    }
    on_ ^= 1;
    Notify();
}

void Toggle::Notify() {
    const ToggleDef* d = def<ToggleDef>();
    if (!on_) {
        SendMessageToTargets(&d->offTargets, this, kMsgTrigger);
        SendMessageToTargets(&d->controlled, this, kMsgStop);
    } else {
        SendMessageToTargets(&d->onTargets, this, kMsgTrigger);
        SendMessageToTargets(&d->controlled, this, kMsgStart);
    }
}

// ---------------------------------------------------------------- Hint
const char* const Hint::kTypeName = "Hint";

Entity* Hint::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Hint, 0x30>())) Hint(type, def);
}

Hint::Hint(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    flags_ = kFlagActive;
    Pause();
}

void Hint::HandleMessage(Entity*, u32) {
    const HintDef* d = def<HintDef>();
    const u32 message = d->useAltMessage ? d->altMessage : d->message;
    SendMessageToTargets(&d->targets, this, message);
    if (d->once) {
        flags_ = (flags_ & ~kFlagActive) | kFlagDestroyed;
        Kill();
    }
}

// ---------------------------------------------------------------- PushAction
const char* const PushAction::kTypeName = "PushAction";

Entity* PushAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PushAction, 0x30>())) PushAction(type, def);
}

PushAction::PushAction(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    flags_ = kFlagActive;
    Pause();
}

void PushAction::HandleMessage(Entity*, u32) {
    gPlayer->Push(def<PushActionDef>()->force);
    Destroy();
}

// ---------------------------------------------------------------- TransformPlayerAction
const char* const TransformPlayerAction::kTypeName = "TransformPlayerAction";

Entity* TransformPlayerAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<TransformPlayerAction, 0x30>())) TransformPlayerAction(type, def);
}

TransformPlayerAction::TransformPlayerAction(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    flags_ = kFlagActive;
    Pause();
}

void TransformPlayerAction::HandleMessage(Entity*, u32) {
    gPlayer->TransformTo(def<TransformPlayerActionDef>()->form);
    Destroy();
}

// ---------------------------------------------------------------- PlayerCutsceneAction
const char* const PlayerCutsceneAction::kTypeName = "PlayerCutsceneAction";

Entity* PlayerCutsceneAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlayerCutsceneAction, 0x34>())) PlayerCutsceneAction(type, def);
}

PlayerCutsceneAction::PlayerCutsceneAction(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    cutscene_ = s8(this->def<PlayerCutsceneActionDef>()->cutscene);
    flags_ |= kFlagActive;
}

void PlayerCutsceneAction::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStart) {
        gPlayerInterface->PlayCutscene(u8(cutscene_), this);
    } else if (msg == kMsgStop) {
        gPlayerInterface->PlayCutscene(kEndCutscene, nullptr);
    }
}

// ---------------------------------------------------------------- POG_GenerateBox
const char* const POG_GenerateBox::kTypeName = "POG_GenerateBox";

Entity* POG_GenerateBox::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<POG_GenerateBox, 0x30>())) POG_GenerateBox(type, def);
}

POG_GenerateBox::POG_GenerateBox(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {}

void POG_GenerateBox::HandleMessage(Entity*, u32) {
    const PogGenerateBoxDef* d = def<PogGenerateBoxDef>();
    const s32 cx = FromFixed(GetPosition().x) + d->width / 2;
    const s32 cy = FromFixed(GetPosition().y) + d->width / 2;
    // The objects in the box are made shifted sideways so that its centre
    // lands on the centre of the view.
    PogOffset offset{};
    offset.fromX = cx;
    offset.toX = (gDisplay->map.layers[gLevel->viewLayer()]->ScrollX() >> 8) + 120;
    offset.applyX = 1;
    gLevel->GeneratePogs(cx, cy, d->width, d->height, &offset);
    SendMessageToTargets(&d->targets, this, kMsgTrigger);
}

// ---------------------------------------------------------------- PlacedSong
const char* const PlacedSong::kTypeName = "PlacedSong";

Entity* PlacedSong::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedSong, 0x34>())) PlacedSong(type, def);
}

PlacedSong::PlacedSong(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    song_ = this->def<PlacedSongDef>()->song;
    flags_ = kFlagActive;
    Pause();
}

void PlacedSong::HandleMessage(Entity*, u32 msg) {
    if (msg < kSongCount) {
        song_ = msg;
        PlaySong(msg);
    }
    if (msg == kMsgStart) {
        PlaySong(song_);
    } else if (msg == kMsgStop) {
        StopSong();
    }
}

// ---------------------------------------------------------------- RespawnPosition
const char* const RespawnPosition::kTypeName = "RespawnPosition";

Entity* RespawnPosition::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<RespawnPosition, 0x30>())) RespawnPosition(type, def);
}

RespawnPosition::RespawnPosition(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    flags_ = kFlagActive;
    Pause();
}

void RespawnPosition::HandleMessage(Entity*, u32) {
    if (!CurrentLevelFlag0()) gPlayer->respawn_ = {GetX(), GetY()};
    Destroy();
}

// ---------------------------------------------------------------- LevelCompleteAction
const char* const LevelCompleteAction::kTypeName = "LevelCompleteAction";

Entity* LevelCompleteAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<LevelCompleteAction, 0x30>())) LevelCompleteAction(type, def);
}

LevelCompleteAction::LevelCompleteAction(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    flags_ = kFlagActive;
    Pause();
}

void LevelCompleteAction::HandleMessage(Entity*, u32 msg) {
    if (!CurrentLevelFlag0()) gPlayer->CompleteLevel(msg == kMsgAltEnding);
    flags_ |= kFlagCompleted;
    Kill();
}

// ---------------------------------------------------------------- GameVariableAccessor
const char* const GameVariableAccessor::kTypeName = "GameVariableAccessor";

Entity* GameVariableAccessor::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<GameVariableAccessor, 0x3c>())) GameVariableAccessor(type, def);
}

GameVariableAccessor::GameVariableAccessor(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    const GameVariable& var = kGameVariables[this->def<GameVariableAccessorDef>()->variable];
    get_ = var.get;
    set_ = var.set;
    value_ = get_();
}

void GameVariableAccessor::Update() {
    if (get_() != value_) {
        value_ = get_();
        Broadcast();
    }
}

void GameVariableAccessor::HandleMessage(Entity*, u32 msg) {
    set_(msg);
    value_ = msg;
    Broadcast();
}

void GameVariableAccessor::Broadcast() {
    SendMessageToTargets(&def<GameVariableAccessorDef>()->targets, this, value_);
}

}  // namespace game
