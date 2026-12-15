// The developer debug screen (built Dec 14 2005; not reachable in normal
// play): profiling, heap usage and the allocation list. Also the key
// double-tap tracker (0x03002004) and a few empty stubs.
// Hand-converted from the ROM (0x08000cc0..0x08001094, 0x08002560..0x08002578).
#include "game/engine.hpp"
#include "game/world.hpp"
#include "system/heap.hpp"

namespace game {

namespace {
// Menu item lists (in IWRAM at 0x03001fd8, 0x03001fe8, 0x03001ffc).
const char* const kMainMenu[] = {"Profiling", "Slow RAM Usage", "Memory Allocation", "Back"};
const char* const kProfileMenuOn[] = {"Disable", "PhysicsSystem::Update()", "Level::Update()",
                                      "PlacedObjectGenerator::Update()", "Back"};
const char* const kProfileMenuOff[] = {"Enable", "Back"};
constexpr s32 kCyclesPerScanline = 1232;

void ShowProfile(u32 index) {  // 0x08000d90
    const Profile* p = ProfileFor(&gProfiler, index);
    DebugPrintf("\nProfile Information\n");
    DebugPrintf("Maximum cycles    %-8d\n", ProfileMaxCycles(p));
    DebugPrintf("        scanlines %-8d\n", ProfileMaxCycles(p) / kCyclesPerScanline);
    DebugPrintf("Average cycles    %-8d\n", ProfileAverageCycles(p));
    DebugPrintf("        scanlines %-8d\n\n", ProfileAverageCycles(p) / kCyclesPerScanline);
    DebugWaitForKey();
}

// True to show the profile menu again.
bool ProfileMenuOn() {  // 0x08000d24
    for (;;) {
        switch (DebugMenuChoice("Profile Menu", const_cast<char**>(kProfileMenuOn), 5)) {
        case 0: return true;
        case 1: ShowProfile(0); break;
        case 2: ShowProfile(1); break;
        case 3: ShowProfile(2); break;
        default: return false;
        }
    }
}

bool ProfileMenuOff() {  // 0x08000d6c
    return DebugMenuChoice("Profile Menu", const_cast<char**>(kProfileMenuOff), 2) == 0;
}

void ProfilingMenu() {  // 0x08000cfc
    while (gProfiler.enabled ? ProfileMenuOn() : ProfileMenuOff()) {}
}

void ShowSlowRamUsage() {  // 0x08000e14
    DebugPrintf("\nSlow RAM Stats:\n");
    DebugPrintf("Available:     %8u\n", heap::Stat(heap::Query::TotalFree));
    DebugPrintf("Largest Block: %8u\n", heap::Stat(heap::Query::LargestFree));
    DebugPrintf("Used Blocks:   %8u\n", heap::Stat(heap::Query::UsedBlocks));
    DebugPrintf("Free Blocks:   %8u\n", heap::Stat(heap::Query::FreeBlocks));
    DebugWaitForKey();
}

// One record at a time: A for the next, B to stop.
void ShowAllocations() {  // 0x08000e7c
    DebugPrintf("\nMemory allocations (A - NEXT/B - EXIT):\n");
    const s32 count = TrackedAllocationCount();
    for (s32 i = 0; i < count; ++i) {
        DebugPrintf("\n");
        DebugPrintf("%s", DescribeTrackedAllocation(u16(i)));  // (the ROM passes it as the format)
        while (!DebugKeyPressed(1) && !DebugKeyPressed(2)) {}
        if (DebugKeyPressed(2)) break;
    }
    DebugPrintf("\nPress a key...\n");
    DebugWaitForKey();
}
}  // namespace

void DebugMainMenu() {  // 0x08000cc0
    for (;;) {
        switch (DebugMenuChoice("Main Menu", const_cast<char**>(kMainMenu), 4)) {
        case 0: ProfilingMenu(); break;
        case 1: ShowSlowRamUsage(); break;
        case 2: ShowAllocations(); break;
        default: return;
        }
    }
}

// ------------------------------------------------------------------ double taps
// (The constructor, 0x08000f9c, zeroes it.)
void KeyDoubleTaps::Create() { gKeyDoubleTaps = new KeyDoubleTaps; }  // 0x08000f68
void KeyDoubleTaps::Destroy() { delete gKeyDoubleTaps; }               // 0x08000f84

// A key pressed again within 15 frames of its last press is a double tap.
void KeyDoubleTaps::Update() {
    const u16 pressed = gKeypad->local.pressed;
    taps = 0;
    for (u32 key = 0; key < 10; ++key) {
        const u16 bit = u16(1u << key);
        if (AnyKey(pressed, bit) && window[key] > 0) taps |= bit;
        if (AnyKey(pressed, bit)) window[key] = 15;
        else if (window[key] > 0) --window[key];
    }
}

// ------------------------------------------------------------------ stubs
void EmptyStub080009b4() {}           // 0x080009b4
u32 ReturnZero08002574() { return 0; }  // 0x08002574
void EmptyStub08002578() {}           // 0x08002578
// 0x08001450: sets byte +0x11 of its argument to 1 (no callers).
// 0x08002560 (__static_ctor_00): constructs the profiler state at 0x03000000
// (0x08052494).
// 0x08001090 / 0x08001094: the x and y accessors of a position, inlined in
// Follower::Update.

KeyDoubleTaps* gKeyDoubleTaps = nullptr;
}  // namespace game
