// The random number generator (0x0805b784..0x0805b9da, 0x0806961c): a
// 31-bit linear congruential generator xored with a 32-bit xorshift.
// Hand-converted from the ROM.
#include "game/engine.hpp"

namespace game {

s32 BiosDiv(s32 num, s32 den);  // 0x08066cd4: SWI 6
s32 BiosMod(s32 num, s32 den);  // 0x08066cce: SWI 6, remainder

namespace {
Random* gRandom;     // 0x03002128
u32 gLcg;            // 0x03001328
u32 gXorShift;       // 0x0300132c
u32 gBitIndex;       // 0x0300212c
u32 gBits;           // 0x03002130
}  // namespace

// 0x0806961c
Random* Random::Instance() {  // 0x0806961c
    if (!gRandom) gRandom = new Random(0x10dcd, 0x1117);
    return gRandom;
}

Random::Random(u32 seed1, u32 seed2) { Seed(seed1, seed2); }  // 0x0805b894

// 0x0805b8a4: the xorshift state must not be 0.
void Random::Seed(u32 seed1, u32 seed2) {  // 0x0805b8a4
    gLcg = seed1;
    gXorShift = seed2 ? seed2 : 1;
}

// 0x0805b8c4, never called.
void Random::GetSeed(u32* seed1, u32* seed2) const {  // 0x0805b8c4
    *seed1 = gLcg;
    *seed2 = gXorShift;
}

// 0x0805b8dc
u32 Random::Next() {  // 0x0805b8dc
    gLcg = (gLcg * 0x10dcd + 1) & 0x7fffffff;
    u32 x = gXorShift;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    gXorShift = x;
    return gLcg ^ gXorShift;
}

// 0x0805b914: divide the range into n equal buckets and retry values that
// fall past the last one (the division is signed, so values with the top
// bit set always retry).
u32 Random::Below(s32 n) {  // 0x0805b914
    if (n < 2) return 0;
    const s32 bucket = BiosDiv(0x7fffffff, n);
    u32 r;
    do r = u32(BiosDiv(s32(Next()), bucket));
    while (r >= u32(n));
    return r;
}

// 0x0805b948
s32 Random::Range(s32 lo, s32 hi) {  // 0x0805b948
    if (lo < hi) return lo + s32(Below(hi - lo + 1));
    return hi + s32(Below(lo - hi + 1));
}

s32 Random::RangeFrom(s32 base, s32 count) { return Range(base, base + count); }      // 0x0805b970
s32 Random::Around(s32 centre, s32 spread) { return Range(centre - spread, centre + spread); }  // 0x0805b97c

// 0x0805b990, never called: hands out the bits of one number, refilled every
// 28 calls (the first 27 calls read bits of 0).
u32 Random::Bit() {  // 0x0805b990
    if (++gBitIndex == 28) {
        do gBits = u32(BiosDiv(s32(Next()), 15));
        while (gBits > 0x0fffffff);
        gBitIndex = 0;
    }
    return (gBits >> gBitIndex) & 1;
}

// 0x0805b784, never called.
u32 RandomBelow(u32 n) { return u32(BiosMod(s32(Random::Instance()->Next()), s32(n))); }  // 0x0805b784

}  // namespace game
