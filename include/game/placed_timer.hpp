// PlacedTimer: a level object that counts down and then messages its targets.
// Hand-converted from the ROM (0x08023ce4-0x08024594); see src/game/placed_timer.cpp.
#pragma once
#include "game/engine.hpp"

namespace game {

// A minutes:seconds:frames clock (60 frames per second), as the game keeps it.
struct ClockTime {
    s16 minutes = 0;
    u8  seconds = 0;
    u8  frames = 0;

    void Normalize();          // carry frames >= 60 into seconds, seconds >= 60 into minutes
    void SetFrames(u32 total); // 0x080696d8: split a frame count into m:s:f
    void Tick();  // count down one frame, stopping at 0:00:00 (inlined by its users)
    u32  TotalFrames() const { return (u32(u16(minutes)) * 60 + seconds) * 60 + frames; }
};

// Current and starting value of a countdown (0x0806971c sets both).
struct Countdown {
    ClockTime remaining;  // +0x64 in PlacedTimer
    ClockTime start;      // +0x68
    void Set(s16 minutes, u8 seconds, u8 frames);
    void SetSeconds(Fixed seconds);  // from 24.8 seconds, as level data gives them (inlined)
};

// Level data a PlacedTimer is created from (pointer kept at +0x60).
struct PlacedTimerDef : PlacedObjectDef {
    TargetList targets;   // +0x14 entities sent kMsgTimerExpired
    u32 duration;         // +0x1c seconds, 24.8 fixed point
    u8  repeat;           // +0x20 restart after firing
    u8  startRunning;     // +0x21 start in TimingState instead of IdleState
    u8  oneShot;          // +0x22 destroy after firing; ignore triggers from itself
};

class PlacedTimer : public Entity {
 public:
    static const char* const kTypeName;  // "PlacedTimer", 0x0806c314

    static TypeId GetTypeId() { return &kTypeName; }  // 0x08024590
    static Entity* Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08023e30
    PlacedTimer(Fixed x, Fixed y, u16 type, const PlacedTimerDef* def);                  // 0x08023d04
    ~PlacedTimer() override = default;                                                   // 0x08023df8

    void* Cast(TypeId id) override { return id == GetTypeId() ? this : Entity::Cast(id); }  // 0x08023ce4
    void Update() override { sm_.Update(this); }           // 0x08023e68 (slot 3)
    const char* GetStateName() const override { return sm_.name(); }  // 0x0802457c (slot 9)

    void HandleMessage(Entity* sender, u32 msg) override;  // 0x08023ecc (slot 25)
    u32  vf0C() const override { return 4; }               // 0x0802458c
    const char* GetClassName() const override { return "PlacedTimer"; }  // 0x08024580

 private:
    void ResetClock();  // 0x08024170
    void OnExpired();   // 0x08024250

    void IdleState_Enter();    // 0x080244e0
    void IdleState_Update() {} // 0x080244fc
    void IdleState_Exit();     // 0x08024500
    void TimingState_Enter() {}  // 0x0802451c
    void TimingState_Update();   // 0x08024520
    void TimingState_Exit() {}   // 0x08024578

    using SM = StateMachine<PlacedTimer>;
    static const SM::State kIdleState;
    static const SM::State kTimingState;

    SM sm_;                      // +0x2c
    const PlacedTimerDef* def_;  // +0x60
    Countdown clock_;            // +0x64
};

}  // namespace game
