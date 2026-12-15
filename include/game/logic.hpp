// Logic objects: message routing, counters and path points. Hand-converted from
// the ROM; see src/game/logic.cpp.
#pragma once
#include "game/actions.hpp"
#include "game/placed_timer.hpp"  // Countdown

namespace game {

// RandomTargetNotifier (0x08024890..): passes each message on to one random target.
struct RandomTargetNotifierDef : PlacedObjectDef { TargetList targets; };  // +0x14
class RandomTargetNotifier : public Entity {
 public:
    GAME_PLACED_CLASS(RandomTargetNotifier)
    static Entity* Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08024924
    RandomTargetNotifier(Fixed x, Fixed y, u16 type, const PlacedObjectDef* def);         // 0x080248b0
    void Update() override {}                                                             // 0x0802495c
    void HandleMessage(Entity* sender, u32 msg) override;                                 // 0x08024960
 private:
    const RandomTargetNotifierDef* def_;  // +0x2c
};

// Waypoint (0x080259e8..): a point on a path. After the level loads, each
// waypoint tells the next one (its first target) that it comes before it.
struct WaypointDef : PlacedObjectDef { u8 pad[4]; TargetList next; };  // +0x18
class Waypoint : public Entity {
 public:
    GAME_PLACED_CLASS(Waypoint)
    static Entity* Create(u32 x, u32 y, u32 z, u32, u16 type, const PlacedObjectDef* def);  // 0x08025a40
    Waypoint(Fixed x, Fixed y, u32 z, u16 type, const PlacedObjectDef* def);              // 0x08025a08
    void Update() override {}                                                             // 0x08025a80
    void HandleMessage(Entity* sender, u32 msg) override;                                 // 0x08025a84
    void OnLevelLoaded() override;                                                        // 0x08025aac
    Waypoint* previous() const { return previous_; }
 private:
    const WaypointDef* def_;        // +0x2c
    Waypoint* previous_ = nullptr;  // +0x30
};

// LogicSwitch (0x0801f2d0..): a gate. While enabled it forwards every other
// message (with its original sender) to one list, while disabled to another.
// 0 / kMsgStart enable it, 1 / kMsgStop disable it. Its enabled flag survives
// level reloads (it registers with the persistent-object registry).
struct LogicSwitchDef : PlacedObjectDef {
    u8 initiallyEnabled;   // +0x14 the default state (0x0801f2fc)
    u8 pad[3];
    TargetList whenDisabled;  // +0x18
    TargetList whenEnabled;   // +0x20
};
class LogicSwitch : public Entity {
 public:
    GAME_PLACED_CLASS(LogicSwitch)
    static Entity* Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0801f304
    LogicSwitch(u16 type, const u32* savedState, const PlacedObjectDef* def);                   // 0x0801f324
    ~LogicSwitch() override;                                                                   // 0x0801f388
    void Update() override {}                                                                  // 0x0801f3c0
    void HandleMessage(Entity* sender, u32 msg) override;                                      // 0x0801f3c4
    void SaveState(u32* out) const override { *out = state_; }                                 // 0x0801f2f0
    // The persistence interface: size of the saved state and its default.
    static u32 SavedStateSize() { return 4; }                                                  // 0x0801f2f8
    static void DefaultState(const PlacedObjectDef* def, u8* out) {                            // 0x0801f2fc
        *out = static_cast<const LogicSwitchDef*>(def)->initiallyEnabled;
    }
 private:
    bool enabled() const { return u8(state_) != 0; }
    u32 state_;                     // +0x2c low byte: enabled
    const LogicSwitchDef* def_;     // +0x30
};

// Accumulator (0x0801f5bc..): a counter between a minimum and a maximum that
// clamps or wraps, and reports its value against a threshold.
//   kMsgStart / kMsgStop  enable / disable it
//   0xfb7                 reset to the initial value
//   0xfb8                 decrement
//   anything else         increment
struct AccumulatorDef : PlacedObjectDef {
    u8  wrap;                 // +0x14 wrap around instead of clamping
    u8  pad[3];
    s32 initial;              // +0x18
    s32 maximum;              // +0x1c
    s32 minimum;              // +0x20
    TargetList onChange;      // +0x24 every change, with the value
    TargetList onEqual;       // +0x2c value == threshold
    TargetList onAbove;       // +0x34 value >  threshold
    TargetList onBelow;       // +0x3c value <  threshold
    TargetList onOverflow;    // +0x44 went past the maximum
    TargetList onUnderflow;   // +0x4c went below the minimum
    u8  removeWhenEqual;      // +0x54
    u8  pad2[3];
    s32 threshold;            // +0x58
};
class Accumulator : public PlacedAction {
 public:
    GAME_PLACED_CLASS(Accumulator)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801f5bc
    Accumulator(u16 type, const PlacedObjectDef* def);                                // 0x0801f5d8
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x0801f648
 private:
    static constexpr u32 kMsgReset = 0xfb7;
    static constexpr u32 kMsgDecrement = 0xfb8;
    void Report();       // the threshold comparison and change message
    void ReachedThreshold();  // 0x0801f7d0
    const AccumulatorDef* d() const { return def<AccumulatorDef>(); }
    s32 value_;          // +0x30
    u8  enabled_ = 1;    // +0x34
};

// Spawner (0x08024ab4..0x080251e0, 0x88 bytes): after an initial delay, and
// once its template (an NPC placed in the level) has been found, spawns copies
// of the template every interval, `count` times, then removes itself. Any
// message while spawning spawns one more; any message while waiting, once the
// delay is over, starts spawning.
struct SpawnerDef : PlacedObjectDef {
    Fixed initialDelay;    // +0x14 seconds, 24.8
    TargetList templ;      // +0x18 the NPC to copy
    u32   count;           // +0x20
    Fixed interval;        // +0x24 seconds, 24.8
};

class Spawner : public Entity {
 public:
    GAME_PLACED_CLASS(Spawner)
    static Entity* Create(u32 x, u32 y, u32 z, u32, u16 type, const PlacedObjectDef* def);  // 0x08024bc4
    Spawner(Fixed x, Fixed y, u32 z, u16 type, const PlacedObjectDef* def);                // 0x08024ad4
    void Update() override { sm_.Update(this); }                                          // 0x08024c84
    const char* GetStateName() const override { return sm_.name(); }                      // 0x080251c8
    void OnLevelLoaded() override { FindTemplate(); }                                     // 0x08024c04
    void HandleMessage(Entity* sender, u32 msg) override;                                 // 0x08024ce8

 private:
    void FindTemplate();
    void SpawnOne();  // 0x0802515c

    void InitialSpawnDelayState_Enter() {}  // 0x08024e88
    void InitialSpawnDelayState_Update();   // 0x08024e8c
    void InitialSpawnDelayState_Exit() {}   // 0x080250b4
    void SpawningState_Enter() { remaining_ = def_->count; }  // 0x080250b8
    void SpawningState_Update();            // 0x080250c0
    void SpawningState_Exit() {}            // 0x08025158

    using SM = StateMachine<Spawner>;
    static const SM::State kInitialSpawnDelayState;
    static const SM::State kSpawningState;

    SM sm_;                       // +0x2c
    const SpawnerDef* def_;       // +0x60
    Countdown delay_;             // +0x64
    Countdown untilNext_;         // +0x6c
    u32 remaining_ = 0;           // +0x74
    u32 z_;                       // +0x78
    Fixed templateX_ = 0;         // +0x7c (stored, not used)
    Fixed templateY_ = 0;         // +0x80 (stored, not used)
    bool foundTemplate_ = false;  // +0x84
};

}  // namespace game
