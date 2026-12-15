// The allocation tracker's queries and the tracked heap calls
// (0x080526c4..0x080528a0). operator new and delete, and the table itself,
// are in src/system/runtime.cpp. Hand-converted from the ROM.
#include "game/engine.hpp"
#include "system/heap.hpp"
#include "system/runtime.hpp"

namespace game {

// 0x080526c4: like operator new.
void* TrackedAlloc(u32 size) {
    void* p = heap::Alloc(s32(size));
    rt::TrackAlloc(p, ++rt::g_newCount);
    return p;
}

// 0x080526e8: like operator delete, but the record goes first.
void TrackedFree(void* p) {
    rt::UntrackAlloc(p);
    if (p) heap::Free(p);
}

s32 TrackedAllocationCount() { return rt::g_allocCount; }  // 0x08052854

// 0x08052864: "A:<address> N:<allocation number>" in a buffer at 0x03001208.
const char* DescribeTrackedAllocation(u16 index) {
    static char text[32];
    const rt::AllocRecord& r = rt::g_allocs[index];
    Sprintf(text, "A:%08X N:%d", reinterpret_cast<u32>(r.ptr), r.tag);  // 0x08050124
    return text;
}

void ResetAllocationTracker() { rt::g_allocCount = 0; }  // 0x08052890 (static constructor)

}  // namespace game
