// memset, memcpy and memmove for the rebuilt ROM. newlib-nano's versions move
// one byte at a time; the original runtime's moved words. They matter because
// the code calls them every frame (MemFill in the sound mixer and the sprite
// bank) and GCC turns zero-initialised structs and copy loops into calls to
// them. These are ARM code in IWRAM (src/system/fast_mem.cpp is in
// ARM_SOURCES) and take precedence over the library's.
#include <cstddef>
#include <cstdint>
#include "gba/hardware.hpp"

// The loops below must not be turned back into calls to these functions.
#pragma GCC optimize("no-tree-loop-distribute-patterns")

namespace {
using Word = u32 __attribute__((may_alias));
using Half = u16 __attribute__((may_alias));

IWRAM_ARM void CopyForward(u8* d, const u8* s, size_t n) {
    if (((reinterpret_cast<uintptr_t>(d) ^ reinterpret_cast<uintptr_t>(s)) & 3) == 0) {
        while (n && (reinterpret_cast<uintptr_t>(d) & 3)) { *d++ = *s++; --n; }
        Word* dw = reinterpret_cast<Word*>(d);
        const Word* sw = reinterpret_cast<const Word*>(s);
        for (; n >= 16; n -= 16) {
            const u32 a = sw[0], b = sw[1], c = sw[2], e = sw[3];
            dw[0] = a; dw[1] = b; dw[2] = c; dw[3] = e;
            dw += 4; sw += 4;
        }
        for (; n >= 4; n -= 4) *dw++ = *sw++;
        d = reinterpret_cast<u8*>(dw);
        s = reinterpret_cast<const u8*>(sw);
    } else if (((reinterpret_cast<uintptr_t>(d) ^ reinterpret_cast<uintptr_t>(s)) & 1) == 0) {
        if (n && (reinterpret_cast<uintptr_t>(d) & 1)) { *d++ = *s++; --n; }
        Half* dh = reinterpret_cast<Half*>(d);
        const Half* sh = reinterpret_cast<const Half*>(s);
        for (; n >= 2; n -= 2) *dh++ = *sh++;
        d = reinterpret_cast<u8*>(dh);
        s = reinterpret_cast<const u8*>(sh);
    }
    while (n--) *d++ = *s++;
}

IWRAM_ARM void CopyBackward(u8* d, const u8* s, size_t n) {
    d += n;
    s += n;
    if (((reinterpret_cast<uintptr_t>(d) ^ reinterpret_cast<uintptr_t>(s)) & 3) == 0) {
        while (n && (reinterpret_cast<uintptr_t>(d) & 3)) { *--d = *--s; --n; }
        Word* dw = reinterpret_cast<Word*>(d);
        const Word* sw = reinterpret_cast<const Word*>(s);
        for (; n >= 4; n -= 4) *--dw = *--sw;
        d = reinterpret_cast<u8*>(dw);
        s = reinterpret_cast<const u8*>(sw);
    }
    while (n--) *--d = *--s;
}
}  // namespace

extern "C" {

IWRAM_ARM void* memset(void* dst, int value, size_t n) {
    u8* d = static_cast<u8*>(dst);
    const u8 v = u8(value);
    while (n && (reinterpret_cast<uintptr_t>(d) & 3)) { *d++ = v; --n; }
    const u32 w = v * 0x01010101u;
    Word* dw = reinterpret_cast<Word*>(d);
    for (; n >= 16; n -= 16) {
        dw[0] = w; dw[1] = w; dw[2] = w; dw[3] = w;
        dw += 4;
    }
    for (; n >= 4; n -= 4) *dw++ = w;
    d = reinterpret_cast<u8*>(dw);
    while (n--) *d++ = v;
    return dst;
}

IWRAM_ARM void* memcpy(void* dst, const void* src, size_t n) {
    CopyForward(static_cast<u8*>(dst), static_cast<const u8*>(src), n);
    return dst;
}

IWRAM_ARM void* memmove(void* dst, const void* src, size_t n) {
    u8* d = static_cast<u8*>(dst);
    const u8* s = static_cast<const u8*>(src);
    if (d <= s || d >= s + n) CopyForward(d, s, n);
    else CopyBackward(d, s, n);
    return dst;
}

}  // extern "C"
