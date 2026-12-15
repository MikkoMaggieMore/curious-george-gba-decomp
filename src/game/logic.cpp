// Logic objects, hand-converted from the ROM.
#include "game/logic.hpp"
#include "game/world.hpp"
#include "game/side_scrolling_npc.hpp"

namespace game {

// ---------------------------------------------------------------- RandomTargetNotifier
const char* const RandomTargetNotifier::kTypeName = "RandomTargetNotifier";

Entity* RandomTargetNotifier::Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<RandomTargetNotifier, 0x30>())) RandomTargetNotifier(Fixed(x), Fixed(y), type, def);
}

RandomTargetNotifier::RandomTargetNotifier(Fixed x, Fixed y, u16 type, const PlacedObjectDef* def)
    : Entity(type, x, y, 0x20), def_(static_cast<const RandomTargetNotifierDef*>(def)) {
    flags_ = kFlagActive;
}

void RandomTargetNotifier::HandleMessage(Entity* sender, u32 msg) {
    SendMessageToRandomTargets(&def_->targets, 1, 1, sender, msg);
}

// ---------------------------------------------------------------- Waypoint
const char* const Waypoint::kTypeName = "Waypoint";

Entity* Waypoint::Create(u32 x, u32 y, u32 z, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Waypoint, 0x34>())) Waypoint(Fixed(x), Fixed(y), z, type, def);
}

// The third coordinate is passed but not stored.
Waypoint::Waypoint(Fixed x, Fixed y, u32, u16 type, const PlacedObjectDef* def)
    : Entity(type, x, y, 0x20), def_(static_cast<const WaypointDef*>(def)) {}

void Waypoint::HandleMessage(Entity*, u32 msg) {
    if (IsDestroyMessage(msg)) Destroy();
}

void Waypoint::OnLevelLoaded() {
    if (Waypoint* next = gLevel->FindTarget<Waypoint>(&def_->next, link_)) next->previous_ = this;
}

// ---------------------------------------------------------------- LogicSwitch
const char* const LogicSwitch::kTypeName = "LogicSwitch";

Entity* LogicSwitch::Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<LogicSwitch, 0x34>())) LogicSwitch(type, reinterpret_cast<const u32*>(savedState), def);
}

LogicSwitch::LogicSwitch(u16 type, const u32* savedState, const PlacedObjectDef* def)
    : Entity(type, 0, 0, 0x20), state_(*savedState), def_(static_cast<const LogicSwitchDef*>(def)) {
    gPersistentObjects->Register(this);
}

LogicSwitch::~LogicSwitch() {
    gPersistentObjects->Unregister(this);
}

void LogicSwitch::HandleMessage(Entity* sender, u32 msg) {
    switch (msg) {
    case 0:
    case kMsgStart:
        state_ = (state_ & ~0xffu) | 1;
        return;
    case 1:
    case kMsgStop:
        state_ &= ~0xffu;
        return;
    default:
        SendMessageToTargets(enabled() ? &def_->whenEnabled : &def_->whenDisabled, sender, msg);
        return;
    }
}

// ---------------------------------------------------------------- Accumulator
const char* const Accumulator::kTypeName = "Accumulator";

Entity* Accumulator::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Accumulator, 0x38>())) Accumulator(type, def);
}

Accumulator::Accumulator(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    value_ = d()->initial;
    flags_ |= kFlagActive;
    Pause();
}

void Accumulator::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStart) {
        enabled_ = 1;
        return;
    }
    if (msg == kMsgStop) {
        enabled_ = 0;
        return;
    }
    if (!enabled_) return;

    if (msg == kMsgReset) {
        value_ = d()->initial;
    } else if (msg == kMsgDecrement) {
        if (--value_ < d()->minimum) {
            value_ = d()->wrap ? d()->maximum : d()->minimum;
            SendMessageToTargets(&d()->onUnderflow, this, u32(value_));
        }
    } else {
        if (++value_ > d()->maximum) {
            value_ = d()->wrap ? d()->minimum : d()->maximum;
            SendMessageToTargets(&d()->onOverflow, this, u32(value_));
        }
    }
    Report();
}

void Accumulator::Report() {
    if (value_ < d()->threshold) {
        SendMessageToTargets(&d()->onBelow, this, u32(value_));
    } else if (value_ == d()->threshold) {
        ReachedThreshold();
    } else {
        SendMessageToTargets(&d()->onAbove, this, u32(value_));
    }
    SendMessageToTargets(&d()->onChange, this, u32(value_));
}

void Accumulator::ReachedThreshold() {
    if (!enabled_) return;
    SendMessageToTargets(&d()->onEqual, this, u32(value_));
    if (d()->removeWhenEqual) Destroy();
}

// ---------------------------------------------------------------- Spawner
const char* const Spawner::kTypeName = "Spawner";

const Spawner::SM::State Spawner::kInitialSpawnDelayState = {
    &Spawner::InitialSpawnDelayState_Enter, &Spawner::InitialSpawnDelayState_Update,
    &Spawner::InitialSpawnDelayState_Exit, "InitialSpawnDelayState"};
const Spawner::SM::State Spawner::kSpawningState = {
    &Spawner::SpawningState_Enter, &Spawner::SpawningState_Update, &Spawner::SpawningState_Exit,
    "SpawningState"};

// Factory entry "Spawner" (table 0x0806a948).
Entity* Spawner::Create(u32 x, u32 y, u32 z, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Spawner, 0x88>())) Spawner(Fixed(x), Fixed(y), z, type, def);
}

Spawner::Spawner(Fixed x, Fixed y, u32 z, u16 type, const PlacedObjectDef* def)
    : Entity(type, x, y, 0x20), def_(static_cast<const SpawnerDef*>(def)), z_(z) {
    delay_.Set(0, 0, 0);
    untilNext_.Set(0, 0, 0);
    delay_.remaining.SetFrames(def_->initialDelay * s32(kFramesPerSecond) >> 8);
    untilNext_.remaining.SetFrames(0);
    sm_.Start(this, kInitialSpawnDelayState);
}

void Spawner::FindTemplate() {
    if (foundTemplate_) return;
    const u32* ids = ResolveTargetIds(&def_->templ);
    if (!ids || !gLevel) return;
    if (Entity* t = gLevel->FindEntity(ids[0], link_)) {
        templateX_ = t->GetX();
        templateY_ = t->GetY();
        foundTemplate_ = true;
    }
}

void Spawner::HandleMessage(Entity*, u32 msg) {
    if (IsDestroyMessage(msg)) {
        Destroy();
    } else if (sm_.Is(kSpawningState)) {
        SpawnOne();
    } else if (delay_.remaining.TotalFrames() == 0) {
        sm_.Change(this, kSpawningState);
    }
}

void Spawner::InitialSpawnDelayState_Update() {
    FindTemplate();
    if (delay_.remaining.TotalFrames() == 0 && foundTemplate_) {
        sm_.Change(this, kSpawningState);
        return;
    }
    delay_.remaining.Tick();
}

void Spawner::SpawningState_Update() {
    if (remaining_ == 0) Kill();  // (and carries on with this frame)
    if (untilNext_.remaining.TotalFrames() == 0) {
        SpawnOne();
        untilNext_.remaining.SetFrames(def_->interval * s32(kFramesPerSecond) >> 8);
    }
    untilNext_.remaining.Tick();
}

// Create an NPC from the template's level data, at the template's position.
void Spawner::SpawnOne() {
    Level* level = gLevel;
    if (const u32* ids = ResolveTargetIds(&def_->templ)) {
        const PlacedObjectDef* templ = level->FindDef(ids[0], link_);
        Entity* npc = SideScrollingNPC::Spawn(ToFixed(templ->x), ToFixed(templ->y), z_, ids[0], templ);
        npc->MarkSpawned(link_);
        npc->OnLevelLoaded();
    }
    --remaining_;
}

}  // namespace game
