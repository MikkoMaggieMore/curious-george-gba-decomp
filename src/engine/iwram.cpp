// The code that runs from IWRAM (copied from ROM 0x083e2998 to 0x03001fa4 at
// boot), other than the sound mixers (src/engine/sound_driver.cpp) and
// CopyBlocks32 (src/engine/runtime_helpers.cpp): the interrupt handler, the
// physics world's parallel-edge test, and the map-attribute readers.
//
// The interrupt handler and the edge test are ARM code. The handler switches
// CPU modes, which C++ cannot do; it is written here as what it does.
#include "game/display.hpp"
#include "game/engine.hpp"
#include "game/physics.hpp"
#include "gba/hardware.hpp"

namespace game {

s32 BiosDiv(s32 num, s32 den);  // SWI 6 (src/engine/runtime_helpers.cpp)

// ---------------------------------------------------------------------------
// Interrupts.

using Irq = void (*)();
extern Irq gIrqTable[];  // 0x0300299c (src/engine/handler_lists.cpp)

// The table's initial entries: ignore it, or (the cartridge was pulled out)
// stop for good.
void IrqIgnore() {}  // 0x030029d4
void IrqHang() {     // 0x030029d8
    for (;;) {
    }
}

namespace {
// The interrupts in the order they are looked at, by table slot.
constexpr u16 kIrqOrder[14] = {
    0x0001,  // 0 VBlank
    0x2000,  // 1 cartridge
    0x0020,  // 2 timer 2 (the sound)
    0x0080,  // 3 serial (the link cable)
    0x0010,  // 4 timer 1 (the link cable)
    0x0002,  // 5 HBlank
    0x0004,  // 6 VCount
    0x0008,  // 7 timer 0
    0x0040,  // 8 timer 3 (the save library's time-out)
    0x0100,  // 9 DMA 0
    0x0200,  // 10 DMA 1
    0x0400,  // 11 DMA 2
    0x0800,  // 12 DMA 3
    0x1000,  // 13 keypad
};
}  // namespace

// Run one interrupt's handler (0x03002920; the slot comes from which call in
// IrqHandler made the call). The interrupt is acknowledged and masked, and
// the handler runs in system mode with IME off, so it cannot be interrupted.
void DispatchIrq(u32 slot, u16 bit) {  // 0x03002920
    REG_IE &= ~bit;
    REG_IF = bit;
    u16 ime = REG_IME;
    REG_IME = 0;
    // (switch to system mode, keeping the I flag of the interrupted code)
    gIrqTable[slot]();
    // (back to IRQ mode with its saved status restored)
    REG_IE |= bit;
    REG_IME = ime;
}

// The IRQ vector (0x03007ffc points here). One handler runs per interrupt:
// the dispatcher leaves IME's value (1) in the register that held the
// pending mask, so the tests after the first match all fail and the other
// pending interrupts come back as a new IRQ.
void IrqHandler() {  // 0x03002898
    u16 pending = REG_IE & REG_IF;  // one 32-bit read of IE and IF
    for (u32 slot = 0; slot < 14; ++slot) {
        if (pending & kIrqOrder[slot]) {
            DispatchIrq(slot, kIrqOrder[slot]);
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// The physics world: a moving edge against a segment parallel to it (the
// case PhysicsWorld::Intersect sends here). All values 16.16.

namespace {
s32 Mul16(s32 a, s32 b) { return s32((s64(a) * b) >> 16); }
// a * b + c * d, summed in 64 bits before the shift (smull, smlal).
s32 Dot16(s32 a, s32 b, s32 c, s32 d) { return s32((s64(a) * b + s64(c) * d) >> 16); }
}  // namespace

// The move, as PhysicsWorld::Move lays it out.
struct ParallelMove {
    s32 x, y;     // +0x00 the edge's start
    s32 ex, ey;   // +0x08 to its end
    s32 mx, my;   // +0x10 the movement
    s32 sx, sy;   // +0x18 the segment's start
    s32 dx, dy;   // +0x20 to its end
};

bool IntersectParallel(const void* move, SweepHit* out) {  // 0x03002558 (veneer 0x08000108)
    const ParallelMove* m = static_cast<const ParallelMove*>(move);
    const s32 dx = m->dx, dy = m->dy;

    // How fast the edge closes on the segment's line, and when it gets there.
    s32 closing = Dot16(dy, m->mx, -dx, m->my);
    if (closing == 0) return false;
    s32 distance = Dot16(dy, m->x - m->sx, -dx, m->y - m->sy);
    s32 t = -BiosDiv(distance, closing >> 8);  // 0..256 = the whole move
    if (t < 0 || t > 0x100) return false;
    t <<= 8;
    out->t = t;
    const s32 px = m->x + Mul16(t, m->mx);
    const s32 py = m->y + Mul16(t, m->my);

    // Then the edge must overlap the segment along it.
    if (Dot16(dx, m->ex, dy, m->ey) > 0) {
        // Same direction.
        if (Dot16(px - (m->sx + dx), dx, py - (m->sy + dy), dy) > 0) return false;
        if (Dot16(m->sx - (px + m->ex), m->ex, m->sy - (py + m->ey), m->ey) > 0) return false;
    } else {
        // Opposite directions.
        if (Dot16(m->ex + px - m->sx - dx, dx, m->ey + py - m->sy - dy, dy) > 0) return false;
        if (Dot16(m->sx - px, dx, m->sy - py, dy) > 0) return false;
    }

    // A vertical segment stops the edge at its x; any other at its y. The
    // other coordinate is the edge's start, not where it got to.
    if (dx == 0) {
        out->x = m->sx;
        out->y = m->y;
    } else {
        out->x = m->x;
        out->y = m->sy;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Map attributes. The display's readers go through TileMap::Attribute (in
// ROM, 0x0806197e) by a long call. Nothing in the code calls them: they are
// only in the member-pointer constants at 0x0806a078.. (read the attribute
// grid / a row).

// The long call.
u8 CallAttribute(TileMap* map, s32 x, s32 y) {  // 0x03002c6c
    return map->Attribute(u32(x), u32(y));
}

// The attributes of a `columns` x `rows` grid of 8-pixel cells from `at`,
// 0xff for cells outside width x height. A cell on row 0 counts as outside.
void ReadAttributeGrid(Display* display, const Entity::Position* at, u8* out, u8 columns,
                       u8 rows, u16 width, u16 height) {  // 0x030029dc
    s32 y = at->y >> 8;
    for (u8 row = 0; row < rows; ++row) {
        s32 x = at->x >> 8;
        for (u8 c = columns; c != 0; --c) {
            if (x >= 0 && x < width && y > 0 && y < height) {
                *out = CallAttribute(&display->map, x, y);
            } else {
                *out = 0xff;
            }
            ++out;
            x += 8;
        }
        y += 8;
    }
}

u8 AttributeAt(Display* display, const Entity::Position* at) {  // 0x03002b90
    return CallAttribute(&display->map, at->x >> 8, at->y >> 8);
}

// `count` cells to the right of `at`, unchecked.
void ReadAttributeRow(Display* display, const Entity::Position* at, u8 count, u8* out) {  // 0x03002bac
    const s32 y = at->y >> 8;
    s32 x = at->x >> 8;
    for (; count != 0; --count) {
        *out++ = CallAttribute(&display->map, x, y);
        x += 8;
    }
}

// TileMap::Attribute written for a run of `pixels` pixels (from 0x03002c88,
// the 5th argument on the stack). Unused, and broken: the cell row is added
// twice, so rows other than the first read the wrong cells, and the loop
// test is inverted. It stores one cell and returns 1 when more than 8 pixels
// are asked for; otherwise it never stops.
u32 ReadAttributeRun(TileMap* map, u32 x, u32 y, s32 pixels, u8* out) {  // 0x03002c8a
    const MapAttributes* a = map->attributes;
    if (!a) return 0;
    const u8* block = a->blockMap + (y >> 5) * a->widthBlocks + (x >> 5);
    const u32 rowOffset = ((y >> 3) & 3) * 4;
    u32 cell = ((x >> 3) & 3) + rowOffset;
    for (;;) {
        const u8* cells = a->blockAttributes + *block * 16;
        do {
            *out = cells[cell + rowOffset];
            pixels -= 8;
            if (pixels > 0) return 1;
            ++out;
            ++cell;
            u32 carry = cell >> 2;
            block += carry;
            cell -= carry * 4;
        } while (cell != 0);
    }
}

// 0x03002df8 (ARM, reached through 0x08066cd8): copy `blocks` 32-byte blocks.
void CopyBlocks32(const void* src, void* dst, u32 blocks) {
    const u32* s = static_cast<const u32*>(src);
    u32* d = static_cast<u32*>(dst);
    for (u32 n = blocks * 8; n != 0; --n) *d++ = *s++;
}
}  // namespace game
