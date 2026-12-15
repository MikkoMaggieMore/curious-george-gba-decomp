// Trigonometry and square roots (0x0805b638..0x0805b892). Hand-converted
// from the ROM. The ROM reads three tables in .rodata; they are described by
// the formulas that reproduce them exactly.
#include "game/engine.hpp"

namespace game {

// ROM 0x083daadc: 256 s16, round(sin(2*pi*a/256) * 32768) clamped to s16,
// except entry 64 (1.0, which does not fit), stored as 0.
extern const s16 kSinTable[256];
// ROM 0x083dacdc: 256 s32, round(tan(pi*i/256) * 256); entry 128 is
// 0x7fffffff. Entries 0-127 are the positive tangents, 129-255 the negative.
extern const s32 kTanTable[256];
// ROM 0x083db0dc: 401 u32, round(sqrt(n) * 256).
extern const u32 kSqrtTable[401];

s32 BiosDiv(s32 num, s32 den);  // 0x08066cd4: SWI 6
u16 BiosSqrt(u32 x);            // 0x0806719c: SWI 8

// 0x0805b638
s32 Sin(u8 angle) {  // 0x0805b638
    if (angle == 0x40) return 0x8000;
    return kSinTable[angle];
}

// The table is in 512ths of a turn and the angle in 256ths: the ROM reads
// entry 2 * (angle & 0x7f) ((angle << 25) >> 22 is its byte offset).
s32 Tan(u8 angle) { return kTanTable[(angle & 0x7f) * 2]; }  // 0x0805b670

// 0x0805b680: binary search for the tangent in the half of the table with
// its sign; the index found (in 512ths of a turn) is halved.
u8 ArcTan(s32 tangent) {  // 0x0805b680
    s32 lo = tangent >= 0 ? 0 : 128;
    s32 hi = tangent >= 0 ? 127 : 255;
    s32 mid;
    s32 diff;
    do {
        mid = (lo + hi) >> 1;
        diff = tangent - kTanTable[mid];
        if (diff > 0) lo = mid + 1;
        else if (diff < 0) hi = mid - 1;
    } while (lo <= hi && diff != 0);
    return u8(tangent >= 0 ? mid >> 1 : (mid >> 1) - 128);
}

// 0x0805b6f8: the angle of (x, y).
u8 ArcTan2(s32 y, s32 x) {  // 0x0805b6f8
    if (x == 0) {
        if (y == 0) return 0;
        return y < 0 ? 0xc0 : 0x40;
    }
    u8 a = ArcTan((y << 8) / x);
    if (x < 0) a = u8(a + 0x80);
    return a;
}

// 0x0805b75c: from the table up to 400, else with the BIOS (8 bits of the
// result are then fraction-less).
Fixed SqrtFixed(u32 n) {  // 0x0805b75c
    if (n <= 400) return Fixed(kSqrtTable[n]);
    return Fixed(u32(BiosSqrt(n)) << 8);
}

// 0x0805b7a4, never called: the square root of x << (bits & ~1), two bits
// at a time.
u32 SqrtScaled(u32 x, u32 bits) {  // 0x0805b7a4
    u32 root = 0, rem = 0;
    for (u32 i = 0; i < (bits >> 1) + 16; ++i) {
        root <<= 1;
        rem = (rem << 2) | (x >> 30);
        x <<= 2;
        const u32 trial = (root << 1) + 1;
        if (rem >= trial) {
            rem -= trial;
            root += 1;
        }
    }
    return root;
}

// 0x0805b870, never called.
u32 Sqrt(u32 x) {  // 0x0805b870
    u32 result = 0;
    for (u32 bit = 1u << 30; bit; bit >>= 2) {
        const u32 trial = result | bit;
        result >>= 1;
        if (x >= trial) {
            x -= trial;
            result |= bit;
        }
    }
    return result;
}

}  // namespace game
