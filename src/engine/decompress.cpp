// Resource decompression (0x080666f8..0x08066cb0). A compressed resource
// starts with a two-letter tag and its 24-bit unpacked size at +2:
//   'ZB' (0x080667c4) LZ77: literal runs and back references with
//        Elias-gamma lengths and offsets of just enough bits;
//   'ZW' (0x080669c8) LZW with 9- to 12-bit codes (256 clears, 257 ends);
//   'DT' (0x08066bec) u16 deltas packed in a fixed number of bits.
// Anything else is stored: a u32 size, then the data.
// All of them write halfwords, so they can unpack straight into VRAM.
#include "game/engine.hpp"

namespace game {

namespace {

// Bits needed to write a number below 256 (0x080668c8; also the sound
// driver's ring sizes).
u8 BitLength(u32 n) {
    u8 bits = 0;
    while (n) {
        ++bits;
        n >>= 1;
    }
    return bits;
}

// Writes bytes two at a time: an even byte waits for its odd neighbour.
struct HalfwordWriter {
    u8* out;
    void Put(u8 b) {
        u32 a = reinterpret_cast<u32>(out);
        if (a & 1) {
            u16 v = u16(b << 8 | out[-1]);
            *reinterpret_cast<u16*>(a - 1) = v;
        } else {
            *reinterpret_cast<u16*>(a) = b;
        }
        ++out;
    }
};

u32 Size24(const u8* src) { return src[2] | src[3] << 8 | src[4] << 16; }

// ---- 'ZB'
struct BitReader {
    const u8* p;
    u32 left;  // bits left in *p
    u32 Bit() {
        if (--left == 0) {
            ++p;
            left = 8;
        }
        return (*p >> (left - 1)) & 1;
    }
    // 1, then a data bit for each 0 flag: the length's bits after its top one.
    u32 Gamma() {
        u32 n = 1;
        while (!Bit()) n = n * 2 + Bit();
        return n;
    }
};

void UnpackZb(const u8* src, u8* dst) {  // 0x080667c4
    const u8* literals = src + 8;
    u8* end = dst + Size24(src);
    BitReader bits{src + (src[5] | src[6] << 8 | src[7] << 16), 1};
    HalfwordWriter w{dst};
    while (w.out != end) {
        if (!bits.Bit()) {
            for (u32 n = bits.Gamma(); n; --n) w.Put(*literals++);
            continue;
        }
        // A back reference: an offset from the start, in as many bits as the
        // output so far needs, then the length less one.
        u32 done = u32(w.out - dst);
        u32 width = done > 0xffff ? BitLength(done >> 16) + 16
                  : done > 0xff   ? BitLength(done >> 8) + 8
                                  : BitLength(done);
        u32 offset = 0;
        do offset = offset * 2 + bits.Bit(); while (--width);
        const u8* from = dst + offset;
        u32 n = bits.Gamma();
        for (s32 i = s32(n); i >= 0; --i) w.Put(*from++);
    }
}

// ---- 'ZW'
// `runs` (from BuildTileRuns) alternates bytes to keep and bytes to drop;
// without it everything is kept.
void UnpackZw(const u8* src, u8* dst, const u32* runs) {  // 0x080669c8
    struct Entry { u8 prefixLow, prefixHigh, ch; };
    Entry* dict = static_cast<Entry*>(HeapAlloc(0x3000));
    u8* stack = static_cast<u8*>(HeapAlloc(0x800));
    const u16 masks[4] = {0x1ff, 0x3ff, 0x7ff, 0xfff};
    const u8* data = src + 5;
    s32 count = -2;      // bytes left in this run
    bool skipping = false;
    const u32* next = nullptr;
    if (runs) {
        next = runs + 1;
        u32 first = *next++;
        if (first == 0) {
            first = *next++;
            skipping = true;
        }
        count = s32(first);
    }
    u32 bitPos = 0, width = 9, limit = 512, nextCode = 258;
    u32 prevCode = 0, prevFirst = 0;
    u8* out = dst;
    u8 pending = 0;
    auto read = [&]() {
        u32 at = bitPos;
        bitPos += width;
        const u8* p = data + (at >> 3);
        u32 v = p[0] | p[1] << 8 | p[2] << 16;
        return (v >> (at & 7)) & masks[width - 9];
    };
    // One byte through the runs; false once the last run has ended (not
    // checked after an odd byte, nor for a dropped first byte of a string).
    auto emit = [&](u8 b, bool checkEnd) {
        bool wasSkipping = skipping;
        if (--count == 0) {
            skipping = !skipping;
            count = s32(*next++);
        }
        if (wasSkipping) return !checkEnd || count + 1 != 0;
        if (reinterpret_cast<u32>(out) & 1) {
            *reinterpret_cast<u16*>(out - 1) = u16(b << 8 | pending);
            ++out;
            return true;  // the ROM does not check for the end here
        }
        pending = b;
        ++out;
        return !checkEnd || count + 1 != 0;
    };
    for (;;) {
        u32 code = read();
        if (code == 257) break;
        if (code == 256) {
            width = 9;
            limit = 512;
            nextCode = 258;
            code = read();
            prevCode = code;
            prevFirst = code;
            if (!emit(u8(code), !skipping)) break;
            continue;
        }
        u32 sp = 0, c = code;
        if (c >= nextCode) {  // the code being defined: previous string + its first byte
            c = prevCode;
            stack[sp++] = u8(prevFirst);
        }
        while (c > 255) {
            stack[sp++] = dict[c].ch;
            c = dict[c].prefixLow | dict[c].prefixHigh << 8;
        }
        prevFirst = c;
        stack[sp++] = u8(c);
        bool more = true;
        while (sp && more) more = emit(stack[--sp], true);
        if (!more) break;
        Entry& e = dict[nextCode++];
        e.ch = u8(prevFirst);
        e.prefixLow = u8(prevCode);
        e.prefixHigh = u8(prevCode >> 8);
        prevCode = code;
        if (nextCode >= limit && width != 12) {
            ++width;
            limit *= 2;
        }
    }
    HeapFree(stack);
    HeapFree(dict);
}

// ---- 'DT'
// +5 bits per delta, +6 bits of the first value; the first value's bytes
// (little-endian) from +7, then the deltas, low bit of each byte first.
void UnpackDt(const u8* src, u16* dst) {  // 0x08066bec
    u16* end = reinterpret_cast<u16*>(reinterpret_cast<u8*>(dst) + Size24(src));
    u32 firstBytes = (src[6] + 7u) >> 3;
    u16 value = 0;
    for (u32 i = firstBytes + 6; i != 6; --i) value = u16(value * 256 + src[i]);
    *dst++ = value;
    if (dst == end) return;
    const u8* p = src + 7 + firstBytes;
    u32 width = src[5], left = width;
    u16 delta = 0;
    for (;; ++p) {
        u32 byte = *p;
        for (u32 b = 0; b < 8; ++b) {
            delta = u16(delta * 2 + (byte & 1));
            byte >>= 1;
            if (--left == 0) {
                value = u16(value + delta);
                *dst++ = value;
                if (dst == end) return;
                delta = 0;
                left = width;
            }
        }
    }
}

void CopyStored(const u8* src, u8* dst) {  // 0x080667aa: whole words
    u32 words = (*reinterpret_cast<const u32*>(src) + 3) >> 2;
    const u32* s = reinterpret_cast<const u32*>(src + 4);
    u32* d = reinterpret_cast<u32*>(dst);
    do *d++ = *s++; while (--words);
}
}  // namespace

// 0 'ZB', 1 'ZW', 2 'DT', 3 stored (the table at 0x0806677c).
u16 CompressionType(const void* src) {  // 0x08066764
    u16 tag = *static_cast<const u16*>(src);
    if (tag == 0x575a) return 1;  // 'ZW'
    if (tag == 0x425a) return 0;  // 'ZB'
    if (tag == 0x5444) return 2;  // 'DT'
    return 3;
}

u32 DecompressedSize(const void* src) {  // 0x0806678c: 0 when stored
    if (CompressionType(src) == 3) return 0;
    return Size24(static_cast<const u8*>(src));
}

// Through the handler table at 0x0806672c (the third argument is 0).
void Decompress(const void* src, void* dst) {  // 0x08066706
    const u8* s = static_cast<const u8*>(src);
    switch (CompressionType(src)) {
    case 0: UnpackZb(s, static_cast<u8*>(dst)); break;
    case 1: UnpackZw(s, static_cast<u8*>(dst), nullptr); break;
    case 2: UnpackDt(s, static_cast<u16*>(dst)); break;
    default: CopyStored(s, static_cast<u8*>(dst)); break;
    }
}

// Only the tiles a list of runs keeps ('ZW' resources).
void DecompressRuns(const void* src, void* dst, const void* runs) {  // 0x080669c8
    UnpackZw(static_cast<const u8*>(src), static_cast<u8*>(dst), static_cast<const u32*>(runs));
}

// A new heap block holding the unpacked resource, or 3 when it is stored.
void* DecompressToHeap(const void* src) {  // 0x0806673c
    u32 size = DecompressedSize(src);
    if (size == 0) return reinterpret_cast<void*>(3);
    void* dst = HeapAlloc(size);
    Decompress(src, dst);
    return dst;
}

void* LoadResourceToHeap(u32 id) { return DecompressToHeap(GetResource(id)); }  // 0x080666f8

// Copy and skip lengths for a sorted list of tile indices (`size` bytes of
// u16s): [0] the byte size of the list, then {keep, drop} pairs in bytes,
// ending with a drop of -1.
u32* BuildTileRuns(const u16* tiles, u32 size, u32 tileBytes) {  // 0x08066c52
    const u16* end = reinterpret_cast<const u16*>(reinterpret_cast<const u8*>(tiles) + size);
    u32* runs = static_cast<u32*>(HeapAlloc(size * 4 + 8));
    u32* out = runs + 1;
    u32 count = 0, prev = 0xffffffff;
    while (tiles != end) {
        u32 t = *tiles++;
        if (t - prev == 1) {
            ++count;
        } else {
            out[0] = tileBytes * count;
            out[1] = tileBytes * (t - prev - 1);
            out += 2;
            count = 1;
        }
        prev = t;
    }
    out[0] = tileBytes * count;
    out[1] = 0xffffffff;
    runs[0] = u32(reinterpret_cast<u8*>(out + 1) - reinterpret_cast<u8*>(runs));
    return runs;
}

}  // namespace game
