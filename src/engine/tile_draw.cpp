// Drawing map blocks into a layer's screen block (0x08062630..0x08062e58).
// The original is hand-written assembly with one copy routine per flip
// (0x080626e8.., 0x080628e8.., 0x0806294c.., 0x08062a68..), picked from
// tables by the entry's top two bits; here they are one Entry() lookup.
//
// A block-map entry: bits 0-13 the block, bit 14 flipped horizontally, bit
// 15 vertically. A block is 4x4 screen entries; flipping it mirrors their
// order and toggles their own flip bits (10 and 11).
//
// Text layers have 32x32-entry screens (64 bytes a row). Affine layers (the
// "large" functions, chosen by a size in BGxCNT bits 14-15) take one byte
// per tile, the entry's low byte, and ignore the flips; only their column
// drawer is used.
#include "game/display.hpp"

namespace game {

namespace {
constexpr u32 kVram = 0x06000000;
const u32 kAffineRow[4] = {16, 32, 64, 128};  // 0x08062b90: bytes per row by size

inline const u16* Block(const MapLayer* l, u32 entry) { return l->blocks + (entry & 0x3fff) * 16; }

inline u16 Entry(const u16* block, u32 row, u32 col, u32 flip) {
    if (flip & 2) row = 3 - row;
    if (flip & 1) col = 3 - col;
    return u16(block[row * 4 + col] ^ (flip << 10));
}

inline void Put16(u32 addr, u16 v) { *reinterpret_cast<volatile u16*>(addr) = v; }

// 0x08062ce8 / 0x08062dd4: one byte of an affine map, by halfword
// read-modify-write.
inline void PutByte(u32 addr, u8 v) {
    volatile u16* p = reinterpret_cast<volatile u16*>(addr & ~1u);
    if (addr & 1) *p = u16((*p & 0xff) | v << 8);
    else *p = u16((*p & 0xff00) | v);
}

// The 0x08062a4c table (0x08062a68, 0x08062a82, 0x08062aac, 0x08062ad2):
// one column of a block, four rows 64 bytes apart. 0x08062afc and 0x08062c00
// are lone returns.
void TextColumn(u32 addr, const u16* block, u32 col, u32 flip) {
    for (u32 r = 0; r < 4; ++r) Put16(addr + r * 64, Entry(block, r, col, flip));
}

// 0x08062dd4: one column of an affine block, rows `stride` bytes apart.
void AffineColumn(u32 addr, const u16* block, u32 col, u32 stride) {
    for (u32 r = 0; r < 4; ++r, addr += stride) PutByte(addr, u8(block[r * 4 + col]));
}
}  // namespace

// 0x08062630: draw one block (block coordinates bx, by) if it is on screen;
// a block cut by the left or right edge gets only its visible columns.
void DrawMapBlock(MapLayer* l, u32 entry, u32 bx, u32 by) {
    s32 px = bx << 5, py = by << 5;
    s32 dx = px - l->x;
    if (dx >= 240) return;
    dx += 32;
    if (dx <= 0) return;
    s32 dy = py - l->y;
    if (dy + 32 < 0 || dy > 160) return;
    u32 addr = kVram | (l->screenOffset + ((py & 0xff) << 3) + ((px & 0xff) >> 2));
    const u16* block = Block(l, entry);
    u32 flip = entry >> 14;
    if (dx < 24) {
        for (u32 n = ((dx + 7) >> 3) & 3, c = 3; n; --n, --c) TextColumn(addr + c * 2, block, c, flip);
    } else if (dx > 248) {
        for (u32 n = ((32 - (dx - 240) + 7) >> 3) & 3, c = 0; n; --n, ++c) TextColumn(addr + c * 2, block, c, flip);
    } else {
        for (u32 r = 0; r < 4; ++r)  // 0x080626e8..0x080627d6
            for (u32 c = 0; c < 4; ++c) Put16(addr + r * 64 + c * 2, Entry(block, r, c, flip));
    }
}

// 0x08062afe, never called: the same for an affine layer.
void DrawAffineMapBlock(MapLayer* l, u32 entry, u32 bx, u32 by) {
    s32 px = bx << 5, py = by << 5;
    s32 size = kAffineRow[l->control >> 14];
    s32 dx = px - l->x;
    if (dx >= 240) return;
    dx += size;
    if (dx <= 0) return;
    s32 dy = py - l->y;
    if (dy + size < 0 || dy > 160) return;
    u32 addr = kVram | (l->screenOffset + ((py & 0xff) << 2) + ((px & 0xff) >> 3));
    const u16* block = Block(l, entry);
    if (dx < 24) {
        for (u32 n = ((dx + 7) >> 3) & 3, c = 3; n; --n, --c) AffineColumn(addr + c * 2, block, c, size);
    } else if (dx > 248) {
        for (u32 n = ((size - (dx - 240) + 7) >> 3) & 3, c = 0; n; --n, ++c) AffineColumn(addr + c * 2, block, c, size);
    } else {
        for (u32 r = 0; r < 4; ++r) {  // 0x08062ba4: rows 64 bytes apart even here
            const u16* b = block + r * 4;
            Put16(addr + r * 64, u16(u8(b[0]) | u8(b[1]) << 8));
            Put16(addr + r * 64 + 2, u16(u8(b[2]) | u8(b[3]) << 8));
        }
    }
}

// 0x080627dc: the tile row at pixel y, from 8 pixels left of the view across
// 33 tiles, wrapping in the map and in the 32-tile screen.
void DrawLayerRow(MapLayer* l, u32 y) {
    u32 width = l->widthBlocks;
    u32 ty = y >> 3, by = ty >> 2;
    if (by >= l->heightBlocks) {
        by -= l->heightBlocks;
        ty -= l->heightBlocks * 4;
    }
    const u16* rowEnd = l->blockMap + by * width + width;
    s32 left = s32(l->x) - 8;
    if (left < 0) left = 0;
    u32 tx = u32(left) >> 3;
    const u16* p = l->blockMap + by * width + (tx >> 2);
    u32 addr = kVram + l->screenOffset + ((ty & 31) << 6) + (((tx & 31) >> 2) << 3);
    u32 row = ty & 3;
    for (u32 n = 8; n; --n) {
        u32 e = *p;
        const u16* block = Block(l, e);
        for (u32 c = 0; c < 4; ++c) Put16(addr + c * 2, Entry(block, row, c, e >> 14));  // 0x080628c0 table
        if (++p == rowEnd) p -= width;
        u32 old = addr;
        addr += 8;
        addr -= (old ^ addr) & 64;  // wrap within the screen row
    }
    if (u32 n = tx & 3) {
        u32 e = *p;
        const u16* block = Block(l, e);
        for (u32 c = 0; c < n; ++c, addr += 2) Put16(addr, Entry(block, row, c, e >> 14));  // 0x080628d0 table
    }
}

// 0x08062990: the tile column at pixel x, from 8 pixels above the view down
// 28 tiles, wrapping in the map and in the screen.
void DrawLayerColumn(MapLayer* l, u32 x) {
    u32 width = l->widthBlocks;
    u32 tx = x >> 3, bx = tx >> 2;
    if (bx >= width) {
        bx -= width;
        tx -= width * 4;
    }
    s32 top = s32(l->y) - 8;
    if (top < 0) top = 0;
    u32 ty = u32(top) >> 3;
    const u16* p = l->blockMap + (ty >> 2) * width + bx;
    const u16* end = l->blockMap + l->heightBlocks * width;
    u32 addr = kVram + l->screenOffset + ((ty & 28) << 6) + ((tx & 31) << 1);
    for (u32 n = 7; n; --n) {
        u32 e = *p;
        TextColumn(addr, Block(l, e), tx & 3, e >> 14);
        p += width;
        if (p >= end) p -= end - l->blockMap;
        u32 old = addr;
        addr += 256;
        addr -= (old ^ addr) & 0x800;  // wrap within the screen
    }
}

// 0x08062c02, never called: DrawLayerRow for an affine layer with 32-byte
// rows.
void DrawAffineLayerRow(MapLayer* l, u32 y) {
    u32 width = l->widthBlocks;
    u32 ty = y >> 3, by = ty >> 2;
    if (by >= l->heightBlocks) {
        by -= l->heightBlocks;
        ty -= l->heightBlocks * 4;
    }
    const u16* rowEnd = l->blockMap + by * width + width;
    s32 left = s32(l->x) - 8;
    if (left < 0) left = 0;
    u32 tx = u32(left) >> 3;
    const u16* p = l->blockMap + by * width + (tx >> 2);
    u32 addr = kVram + l->screenOffset + ((ty & 31) << 5) + (tx & 28);
    u32 row = ty & 3;
    for (u32 n = 8; n; --n) {
        const u16* b = Block(l, *p) + row * 4;  // 0x08062cd0
        Put16(addr, u16(u8(b[0]) | u8(b[1]) << 8));
        Put16(addr + 2, u16(u8(b[2]) | u8(b[3]) << 8));
        if (++p == rowEnd) p -= width;
        u32 old = addr;
        addr += 4;
        addr -= (old ^ addr) & 32;
    }
    if (u32 n = tx & 3) {
        const u16* b = Block(l, *p) + row * 4;
        for (u32 c = 0; c < n; ++c, ++addr) PutByte(addr, u8(b[c]));  // 0x08062ce8
    }
}

// 0x08062d16: DrawLayerColumn for an affine layer: a column the screen's
// height, its row size from BGxCNT.
void DrawLargeLayerColumn(MapLayer* l, u32 x) {
    u32 stride = kAffineRow[l->control >> 14];
    u32 width = l->widthBlocks;
    u32 tx = x >> 3, bx = tx >> 2;
    if (bx >= width) {
        bx -= width;
        tx -= width * 4;
    }
    s32 top = s32(l->y) - 8;
    if (top < 0) top = 0;
    u32 ty = u32(top) >> 3;
    const u16* p = l->blockMap + (ty >> 2) * width + bx;
    const u16* end = l->blockMap + l->heightBlocks * width;
    u32 addr = kVram + l->screenOffset + (ty & (stride - 4)) * stride + (tx & (stride - 1));
    for (u32 n = stride >> 2; n; --n) {
        AffineColumn(addr, Block(l, *p), tx & 3, stride);
        p += width;
        if (p >= end) p -= end - l->blockMap;
        u32 old = addr;
        addr += stride * 4;
        addr -= (old ^ addr) & (stride * stride);
    }
}

}  // namespace game
