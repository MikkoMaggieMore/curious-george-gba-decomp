// Small run-time helpers from 0x08050d10..0x080510d6: the CRC, memory and
// string helpers, the "stop here" traps, and a few switches nothing calls.
// Hand-converted from the ROM.
#include "game/display.hpp"
#include "game/engine.hpp"
#include "gba/hardware.hpp"
#include "system/heap.hpp"
#include "system/misc.hpp"

extern "C" void* memset(void* p, int c, unsigned n);  // 0x0804f7fc (the C library's)

namespace game {

// ------------------------------------------------------------------ frame count
u32 gVBlankCount;  // 0x03001f60: increased by the VBlank interrupt (VBlankCopy, src/game/boot.cpp)
u32 FrameCounter() { return gVBlankCount; }  // 0x0805010c

// ------------------------------------------------------------------ CRC
// CRC-16/ARC bytes (reflected polynomial 0xa001) from 0xffff; the ROM reads
// a 256-entry table at 0x083da86c, which this computes.
namespace {
u16 CrcTableEntry(u8 i) {
    u16 c = i;
    for (int b = 0; b < 8; ++b) c = (c & 1) ? u16((c >> 1) ^ 0xa001) : u16(c >> 1);
    return c;
}
u16 CrcStep(u16 crc, u8 byte) { return u16((crc >> 8) ^ CrcTableEntry(u8(crc ^ byte))); }
}  // namespace

// 0x08050d10
u16 Crc16(const u8* data, u32 size) {
    u16 crc = 0xffff;
    while (size--) crc = CrcStep(crc, *data++);
    return crc;
}

// 0x08050df0 and 0x08050dfc, never called: the same CRC in steps.
void CrcStart(u16* crc) { *crc = 0xffff; }
void CrcAdd(u16* crc, const u8* data, u32 size) {
    while (size--) *crc = CrcStep(*crc, *data++);
}

// ------------------------------------------------------------------ traps
// Spots the original code stops at for good (failed checks; the callers are
// the pure-virtual and allocation-failure paths at 0x08069226..0x08069258).
[[noreturn]] void Trap08050f04() { for (;;) {} }  // 0x08050f04
[[noreturn]] void Trap08050f0c() { for (;;) {} }  // 0x08050f0c  // never called
[[noreturn]] void Trap08050f10() { for (;;) {} }  // 0x08050f10
[[noreturn]] void Trap08050fac() { for (;;) {} }  // 0x08050fac
u32 ReturnZero08050f08() { return 0; }  // 0x08050f08, called from 0x08061852

// ------------------------------------------------------------------ memory
void MemCopy(void* dst, const void* src, u32 size) { sys::Copy(dst, src, size); }  // 0x08050bd8

// 0x08050f14, never called: allocate count * size bytes (not cleared).
void* AllocArray(u32 count, u32 size) { return heap::Alloc(s32(count * size)); }
// 0x08050f20, never called.
void FreeBlock(void* p) { heap::Free(p); }

// 0x08050f2c (32 callers): copy unless source and destination are the same.
void* CopyIfDifferent(void* dst, const void* src, u32 size) {
    if (dst != src) sys::Copy(dst, src, size);
    return dst;
}

// 0x08050f40 (11 callers)
void* MemFill(void* dst, u8 value, u32 size) {
    memset(dst, value, size);
    return dst;
}

// 0x08050f54, never called: copy whole words (size a multiple of 4).
void* CopyWords(void* dst, const void* src, u32 size) {
    u32* d = static_cast<u32*>(dst);
    const u32* s = static_cast<const u32*>(src);
    for (; size; size -= 4) *d++ = *s++;
    return dst;
}

// 0x08050fb0, never called: strcpy that returns the length.
u32 StrCopy(char* dst, const char* src) {
    u32 n = 0;
    while ((*dst++ = *src++) != 0) ++n;
    return n;
}

// 0x0805105c, never called: wait for `frames` VBlanks.
void WaitFrames(u16 frames) {
    for (u16 i = 0; i < frames; ++i) WaitForVBlank();
}

void Nothing0805107c() {}  // 0x0805107c, called from 0x080611ea

// 0x080510cc: blank the screen while start-up runs.
void InitInterrupts() { REG_DISPCNT = 0; }

// 0x080510d8, never called: write v in decimal, returning the length. (For
// v = 0 the ROM divides by zero.)
u16 UIntToString(u32 v, char* out) {
    u32 place = 1;
    while (place <= v) place *= 10;
    u16 n = 0;
    do {
        place /= 10;
        const u8 digit = u8(v / place);
        out[n++] = char('0' + digit);
        v -= digit * place;
    } while (place > 1);
    out[n] = 0;
    return n;
}

// ------------------------------------------------------------------ unused switches
// 0x0300210c / 0x03002110, written only by these (never-called) functions.
u32 gUnusedFlag210c;
u32 gUnusedFlag2110;
void SetUnusedFlags() { gUnusedFlag210c = 1; gUnusedFlag2110 = 0; }  // 0x08051080
void ClearUnusedFlag210c() { gUnusedFlag210c = 0; }               // 0x08051098
void SetUnusedFlag210c() { gUnusedFlag210c = 1; }                 // 0x080510a4
// 0x080510b0, never called: VBlank, timer 2 and timer 3 interrupts on.
void EnableBasicInterrupts() {
    REG_IME = 1;
    REG_IE = 0x61;
    REG_DISPSTAT = 8;
}

// ------------------------------------------------------------------ BIOS calls
// Two copies of the SWI wrappers: 0x08066cce / 0x08066cd4 next to the
// decompressors, and 0x08067190.. with the EEPROM code. SWI 6 returns the
// quotient in r0 and the remainder in r1. Before them, 0x08066cb0, 0x08066cb2,
// 0x08066cb4, 0x08066cb6, 0x08066cb8, 0x08066cba, 0x08066cbc, 0x08066cbe and 0x08066cc0
// are the compiler's _call_via_r0.._call_via_r8 (`bx rN`), which C++ calls
// through pointers do without.
s32 BiosDiv(s32 num, s32 den) { return num / den; }   // 0x08066cd4, 0x08067190: SWI 6
s32 BiosMod(s32 num, s32 den) { return num % den; }   // 0x08066cce, 0x08067194: SWI 6, r1
u16 BiosSqrt(u32 x) {                                 // 0x0806719c: SWI 8
    u32 r = 0;
    for (u32 bit = 1u << 30; bit; bit >>= 2) {
        if (x >= r + bit) {
            x -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    }
    return u16(r);
}
void WaitForVBlank() { asm volatile("swi 0x05" ::: "r0", "r1", "r2", "r3", "memory"); }  // 0x080671a0: SWI 5 (r2 = 0)

}  // namespace game
