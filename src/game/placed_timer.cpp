// PlacedTimer, hand-converted from the ROM into readable C++.
//
// Source: the machine-converted src/decomp/game/PlacedTimer.cpp and the ROM
// itself. Behaviour follows the ROM; names are inferred from it. The function
// at each ROM address is noted so the two can be compared.
#include "game/placed_timer.hpp"

namespace game {

namespace {
constexpr u32 kSecondsPerMinute = 60;
}  // namespace

const char* const PlacedTimer::kTypeName = "PlacedTimer";

const PlacedTimer::SM::State PlacedTimer::kIdleState = {
    &PlacedTimer::IdleState_Enter, &PlacedTimer::IdleState_Update, &PlacedTimer::IdleState_Exit, "IdleState"};

const PlacedTimer::SM::State PlacedTimer::kTimingState = {
    &PlacedTimer::TimingState_Enter, &PlacedTimer::TimingState_Update, &PlacedTimer::TimingState_Exit, "TimingState"};

// ---------------------------------------------------------------- ClockTime

void ClockTime::Normalize() {
    while (frames >= kFramesPerSecond) {
        frames -= kFramesPerSecond;
        ++seconds;
    }
    while (seconds >= kSecondsPerMinute) {
        seconds -= kSecondsPerMinute;
        ++minutes;
    }
}

// 0x080696d8 (divides by multiplying by reciprocals)
void ClockTime::SetFrames(u32 total) {
    minutes = s16(total / (kSecondsPerMinute * kFramesPerSecond));
    total -= u32(u16(minutes)) * kSecondsPerMinute * kFramesPerSecond;
    seconds = u8(total / kFramesPerSecond);
    frames = u8(total - seconds * kFramesPerSecond);
}

void ClockTime::Tick() {
    if (frames != 0) {
        --frames;
    } else if (seconds != 0) {
        --seconds;
        frames = kFramesPerSecond - 1;
    } else if (minutes != 0) {
        --minutes;
        seconds = kSecondsPerMinute - 1;
        frames = kFramesPerSecond - 1;
    }
}

// 0x0806971c
void Countdown::Set(s16 minutes, u8 seconds, u8 frames) {
    remaining = {minutes, seconds, frames};
    remaining.Normalize();
    start = {minutes, seconds, frames};
    start.Normalize();
}

void Countdown::SetSeconds(Fixed seconds) {
    const u32 whole = u32(seconds) >> 8;
    const u32 frames = ((u32(seconds) & 0xff) * kFramesPerSecond) >> 8;
    Set(s16(whole / kSecondsPerMinute), u8(whole % kSecondsPerMinute), u8(frames));
}

// ---------------------------------------------------------------- PlacedTimer

// 0x08023e30: factory entry "PlacedTimer" (table 0x0806a938); object size 0x6c.
Entity* PlacedTimer::Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedTimer, 0x6c>())) PlacedTimer(Fixed(x), Fixed(y), type, static_cast<const PlacedTimerDef*>(def));
}

// 0x08023d04
PlacedTimer::PlacedTimer(Fixed x, Fixed y, u16 type, const PlacedTimerDef* def)
    : Entity(type, x, y, 0x20), def_(def) {
    clock_.Set(0, 0, 0);
    flags_ |= kFlagActive;
    ResetClock();
    sm_.Start(this, def_->startRunning ? kTimingState : kIdleState);
}

// 0x08024170: load the countdown from the level data's 24.8 fixed-point seconds.
void PlacedTimer::ResetClock() {
    clock_.SetSeconds(def_->duration);
}

// 0x08024250: the countdown reached zero.
void PlacedTimer::OnExpired() {
    SendMessageToTargets(&def_->targets, this, kMsgTrigger);
    if (def_->oneShot) {
        Destroy();
        return;
    }
    ResetClock();
    sm_.Change(this, def_->repeat ? kTimingState : kIdleState);
}

// 0x08023ecc
void PlacedTimer::HandleMessage(Entity* sender, u32 msg) {
    switch (msg) {
    case kMsgStop:
        ResetClock();
        sm_.Change(this, kIdleState);
        break;
    case kMsgDestroyA:
    case kMsgDestroyB:
        Destroy();
        break;
    default:
        // Any other message starts the countdown, unless a one-shot timer sent it to itself.
        if (sender != this || !def_->oneShot) sm_.Change(this, kTimingState);
        break;
    }
}

// 0x080244e0
// The timer is paused while idle. (This sets the pause count directly rather
// than calling Pause().)
void PlacedTimer::IdleState_Enter() {
    OnPause();
    pauseCount_ = 1;
}

// 0x08024500
void PlacedTimer::IdleState_Exit() {
    OnResume();
    pauseCount_ = 0;
}

// 0x08024520: count down one frame.
void PlacedTimer::TimingState_Update() {
    ClockTime& t = clock_.remaining;
    t.Tick();
    if (t.TotalFrames() == 0) OnExpired();
}

}  // namespace game
