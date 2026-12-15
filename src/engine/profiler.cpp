// The frame profiler (0x08052494..0x08052688). The debug screen reads it,
// but nothing starts it in the retail game (Init, Begin, End and EndFrame
// have no callers), so every record stays empty. Hand-converted from the ROM.
#include "game/engine.hpp"
#include "gba/hardware.hpp"
#include "system/heap.hpp"

extern "C" void* memset(void* p, int c, unsigned n);  // 0x0804f7fc

namespace game {

// One measured function (20 bytes). Times are timer ticks of 64 cycles.
struct Profile {
    u8  running;    // +0x00
    u16 start;      // +0x02 timer value at Begin
    u16 thisFrame;  // +0x04 time spent so far this frame
    u16 longest;    // +0x06 longest frame
    u16 frames;     // +0x08 frames measured
    u32 total;      // +0x0c sum over all frames
    u32 lastFrame;  // +0x10
};

Profiler gProfiler;  // 0x03000000

// 0x080525d4 clears a record (running, start, thisFrame, longest, frames and
// total); 0x080525e4 is its destructor (delete when bit 0 of the flags is
// set). The ROM uses memset instead, so neither is called.

namespace {
void Start(Profile* p, u16 now) {  // 0x080525fc
    p->start = now;
    p->running = 1;
}
void Stop(Profile* p, u16 now) {  // 0x08052604
    p->thisFrame = u16(p->thisFrame + (now - p->start));
    p->running = 0;
}
void CloseFrame(Profile* p) {  // 0x0805262c
    ++p->frames;
    if (p->longest < p->thisFrame) p->longest = p->thisFrame;
    p->total += p->thisFrame;
    p->lastFrame = p->thisFrame;
    p->thisFrame = 0;
}
}  // namespace

// 0x08052494 and 0x080524a8: the constructor and destructor.
void Profiler::Construct() {  // 0x08052494
    vptr = reinterpret_cast<const void*>(0x02005a64);
    enabled = 0;
    timer = nullptr;
    count = 0;
}
void Profiler::Destruct() { vptr = reinterpret_cast<const void*>(0x02005a64); }  // 0x080524a8

// 0x080524c8: allocate the records and start timer timerIndex counting up
// from 0 in 64-cycle steps (prescaler 1, no cascade, no interrupt).
bool Profiler::Init(u32 n, u32 timerIndex) {  // 0x080524c8
    timer = reinterpret_cast<volatile u16*>(0x04000100 + timerIndex * 4);
    records = static_cast<Profile*>(heap::Alloc(s32(n * sizeof(Profile))));
    memset(records, 0, n * sizeof(Profile));
    if (!records) return false;
    count = n;
    volatile u8* control = reinterpret_cast<volatile u8*>(timer) + 2;
    *control &= ~4;
    *control = u8((*control & ~3) | 1);
    *control &= ~0x40;
    timer[0] = 0;
    *control |= 0x80;
    enabled = 1;
    return true;
}

// 0x0805254c
void Profiler::Shutdown() {  // 0x0805254c
    if (!enabled) return;
    heap::Free(records);
    records = nullptr;
}

void Profiler::Begin(u32 i) { Start(&records[i], *timer); }  // 0x08052568
void Profiler::End(u32 i) { Stop(&records[i], *timer); }     // 0x08052584

// 0x080525a0: called once a frame to close every record's frame.
void Profiler::EndFrame() {  // 0x080525a0
    for (u32 i = 0; i < count; ++i) CloseFrame(&records[i]);
}

bool Profiler::Enabled() const { return enabled; }  // 0x08052680 (0x08052684 is a copy)

Profile* ProfileFor(Profiler* profiler, u32 index) { return profiler->records + index; }  // 0x080525c8

s32 ProfileMaxCycles(const Profile* p) { return p->longest << 6; }  // 0x08052654

// 0x0805265c
s32 ProfileAverageCycles(const Profile* p) {  // 0x0805265c
    if (p->frames == 0) return 0;
    return s32((p->total << 6) / p->frames);
}

// 0x08052678: the last frame's time in cycles.
s32 ProfileLastCycles(const Profile* p) { return s32(p->lastFrame << 6); }

}  // namespace game
