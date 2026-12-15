// C++ runtime and boot-time setup.
//
// Evidence that the game is C++ (compiled with an old g++, 2.95/3.x era):
//  * 0x08052688 is operator new (225 call sites) and 0x080526ac is
//    operator delete (61 call sites), both layered on heap::Alloc/Free.
//  * 0x0804f898 is __do_global_ctors, walking 18 static-constructor pointers
//    at ROM 0x083dc820..0x083dc868.
//  * Constructors return `this`, and destructors take a flags argument whose
//    bit 0 means "also delete", which is the pre-3.0 g++ ABI (see 0x0801b5d8 /
//    0x0801b64c). Objects carry several vtable pointers (multiple inheritance),
//    and the vtables live in EWRAM because they are part of .data.
#include <cstddef>
#include "gba/hardware.hpp"
#include "system/heap.hpp"
#include "system/runtime.hpp"

namespace rt {

// ---- allocation tracker (debug aid left in the retail build) --------------
// IWRAM 0x03000200: pairs of {pointer, tag}; count at IWRAM 0x03001200.
AllocRecord g_allocs[512];
s32 g_allocCount;
u32 g_newCount;  // IWRAM 0x030001f8: number of operator new calls
// IWRAM 0x03002114: allocation numbers to stop at, ending with -1. The list
// holds only the -1, and the scan does nothing with what it finds (a place
// for a debugger breakpoint).
s32 g_breakOnAlloc[] = {-1};

// 0x08052700
void TrackAlloc(void* p, u32 tag) {
    for (const s32* b = g_breakOnAlloc; *b != -1; ++b) {}
    g_allocs[g_allocCount].ptr = p;
    g_allocs[g_allocCount].tag = tag;
    ++g_allocCount;
}

// 0x0805274c: remove p from the table, keeping the order of the remaining
// entries (the ROM's search loop is unrolled 4x).
void UntrackAlloc(void* p) {
    s32 i = 0;
    while (i < g_allocCount && g_allocs[i].ptr != p) ++i;
    if (i >= g_allocCount) return;
    for (++i; i < g_allocCount; ++i) g_allocs[i - 1] = g_allocs[i];
    --g_allocCount;
}

// ---- section copy and static constructors ---------------------------------
struct CopyEntry { u32 src, dst, dstEnd; };
// ROM 0x0804f8c0, zero-terminated:
//   0x083e2998 -> IWRAM 0x03001fa4..0x03002ea0  (3836 bytes: IRQ handler and other IWRAM code)
//   0x083dc874 -> EWRAM 0x02000000..0x02006124  (24868 bytes: .data, including vtables)
using Ctor = void (*)();
// In the rebuilt ROM these come from tools/rom/rom.ld (.init_array/.fini_array).
extern "C" const CopyEntry __copy_table[];
extern "C" Ctor const __ctors_start[];  // ROM 0x083dc820
extern "C" Ctor const __ctors_end[];    // ROM 0x083dc868
extern "C" Ctor const __dtors_start[];
extern "C" Ctor const __dtors_end[];
extern "C" u8 __heap_start[];           // 0x02006124 in the original
extern "C" u8 __heap_end[];             // 0x02040000
static const CopyEntry* const kCopyTable = __copy_table;

// 0x0804f898
void DoGlobalCtors() {
    for (const Ctor* c = __ctors_start; c != __ctors_end; ++c) (*c)();
}

// 0x0804f92c: run the static destructors (ROM 0x083dc868..0x083dc874), which
// 0x0804f88c calls when AgbMain returns.
void DoGlobalDtors() {
    for (const Ctor* d = __dtors_start; d != __dtors_end; ++d) (*d)();
}
void CallAtExit() { DoGlobalDtors(); }  // 0x0804f88c

// 0x0804f950, never called: enable the VBlank interrupt (IE = 1, DISPSTAT
// VBlank IRQ, IME = 1) and clear DISPCNT.
void EnableVBlankInterruptOnly() {
    REG_IE = 1;
    REG_DISPSTAT = 8;
    REG_DISPCNT = 0;
    REG_IME = 1;
}

// 0x0804f7fc is the C library's memset (byte fill, then words 16 bytes at a
// time); it is not converted.

// 0x0804f870 (the copy loop itself runs in ARM code reached through a veneer)
void CopyInitSections() {
    for (const CopyEntry* e = kCopyTable; e->src; ++e) {
        const u32 bytes = e->dstEnd - e->dst;
        if (bytes) {
            REG_DMA3SAD = e->src;
            REG_DMA3DAD = e->dst;
            REG_DMA3CNT = (bytes >> 2) | 0x84000000;  // enable, 32-bit units
        }
    }
    DoGlobalCtors();
}

// ---- hardware init ---------------------------------------------------------
// 0x08050fd0: first call made by AgbMain.
// 0x0806146c / 0x08061478: keep IWRAM's first word on the stack while the
// memory is cleared (the restored value is not used).
static u32 SaveIwramWord() { return *reinterpret_cast<volatile u32*>(gba::IWRAM); }
void HardwareInit() {
    REG_WAITCNT = 0x45B4;
    const u32 saved = SaveIwramWord();
    static volatile u32 zero;  // the ROM uses a stack slot
    zero = 0;
    auto fill = [](u32 dst, u32 cnt) {
        REG_DMA3SAD = reinterpret_cast<u32>(&zero);
        REG_DMA3DAD = dst;
        REG_DMA3CNT = cnt;  // 0x85...: enable, 32-bit, fixed source
        (void)REG_DMA3CNT;
    };
    fill(gba::IWRAM, 0x85001EE8);  // 0x7BA0 bytes; the stacks above are left alone
    fill(gba::EWRAM, 0x85010000);
    fill(gba::VRAM,  0x85006000);
    fill(gba::OAM,   0x85000100);
    heap::Init(__heap_start, u32(__heap_end - __heap_start));  // 0x0806318c: 0x02006124, 0x39ED0 + 12 bytes
    CopyInitSections();
    (void)saved;
}

}  // namespace rt

// ---- global new/delete ----------------------------------------------------
// 0x08052688. The second word stored with each pointer is its allocation
// number (the count of operator new calls so far).
void* operator new(std::size_t n) {
    void* p = heap::Alloc(static_cast<s32>(n));
    rt::TrackAlloc(p, ++rt::g_newCount);
    return p;
}

// 0x080526ac
void operator delete(void* p) noexcept {
    if (p) heap::Free(p);
    rt::UntrackAlloc(p);
}
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

// ---- C++ ABI support for the modern toolchain -------------------------------
// The original program never returns from AgbMain, so registered static
// destructors are not recorded (g++ 2.95 used the .dtors list instead).
extern "C" {
void* __dso_handle = nullptr;
int __aeabi_atexit(void*, void (*)(void*), void*) { return 0; }
void __cxa_pure_virtual() { for (;;) {} }
// No threads: a function-local static is constructed on its first call.
int __cxa_guard_acquire(u32* g) { return !*reinterpret_cast<u8*>(g); }
void __cxa_guard_release(u32* g) { *reinterpret_cast<u8*>(g) = 1; }
void __cxa_guard_abort(u32*) {}
}
