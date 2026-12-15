// The collision edge of a map cell (0x08027bfc..0x0802834e). Hand-converted
// from the ROM.
#include "game/physics.hpp"
#include "game/display.hpp"

namespace game {

namespace {
constexpr s32 kCell = 8 << 16;  // a cell's side, 16.16

s32 CellCoord(s32 cell) { return cell << 19; }

// 0x08027bfc: whether a cell blocks (cells outside the map do). Only the
// solid attributes count: full tiles, one-way and ledge tiles, and slopes.
bool CellSolid(s32 cellX, s32 cellY, const Body* body) {
    const BackgroundLayer* map = gDisplay->map.layers[body->flags & 3];
    if (cellX >= map->MapWidthBlocks() * 4 || cellX < 0) return true;
    if (cellY >= map->MapHeightBlocks() * 4 || cellY < 0) return true;
    switch (gDisplay->TileAttribute(cellX << 11, cellY << 11)) {
        case 1: case 2: case 5: case 10: case 11:
        case 0x10: case 0x11: case 0x12:
        case 0x20: case 0x21: case 0x22:
        case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35:
        case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45:
        case 0x80:
            return true;
        default:
            return false;
    }
}

void Set(Segment* s, s32 x, s32 y, s32 dx, s32 dy, s32 slope) { *s = {x, y, dx, dy, slope}; }
}  // namespace

// 0x08028288: a full cell shows the face toward the body, unless the next
// cell that way is solid too.
static bool FullCell(u8 side, const Body* body, Segment* out, u32* type, s32 cx, s32 cy) {
    switch (side) {
        case SweepHit::kUp:  // its bottom
            if (CellSolid(cx, cy + 1, body)) return false;
            Set(out, CellCoord(cx), CellCoord(cy + 1), kCell, 0, 0);
            break;
        case SweepHit::kRight:  // its left side
            if (CellSolid(cx - 1, cy, body)) return false;
            Set(out, CellCoord(cx), CellCoord(cy), 0, kCell, 0);
            break;
        case SweepHit::kDown:  // its top
            if (CellSolid(cx, cy - 1, body)) return false;
            Set(out, CellCoord(cx), CellCoord(cy), kCell, 0, 0);
            break;
        case SweepHit::kLeft:  // its right side
            if (CellSolid(cx + 1, cy, body)) return false;
            Set(out, CellCoord(cx + 1), CellCoord(cy), 0, kCell, 0);
            break;
        default:
            return false;
    }
    *type = side;
    return true;
}

// 0x08027e78
bool TileQuery::Find(Segment* out, u32* type, s32 cx, s32 cy) const {
    const u8 attr = gDisplay->TileAttribute(cx << 11, cy << 11);
    switch (attr) {
        case 1: case 0x80:
            return FullCell(side, body, out, type, cx, cy);

        // Platforms: a top to land on; 10 and 11 are also walls on their
        // left / right side when nothing is beside or above that side.
        case 2: case 5: case 10: case 11:
            if (side == SweepHit::kRight) {
                if (attr != 10) return false;
                if (CellSolid(cx - 1, cy, body) || CellSolid(cx - 1, cy - 1, body)) return false;
                Set(out, CellCoord(cx), CellCoord(cy), 0, kCell, 0);
            } else if (side == SweepHit::kDown) {
                Set(out, CellCoord(cx), CellCoord(cy), kCell, 0, 0);
            } else if (side == SweepHit::kLeft) {
                if (attr != 11) return false;
                if (CellSolid(cx + 1, cy, body) || CellSolid(cx + 1, cy - 1, body)) return false;
                Set(out, CellCoord(cx + 1), CellCoord(cy), 0, kCell, 0);
            } else {
                return false;
            }
            *type = side;
            return true;

        // Slopes, met moving right or down (rising to the right) or down or
        // left (falling to the right). Their type is 2.
        case 0x10: case 0x11: case 0x12:  // 45 degrees up
            if (u8(side - 1) > 1) return false;
            Set(out, CellCoord(cx), CellCoord(cy + 1), kCell, -kCell, -0x10000);
            break;
        case 0x20: case 0x21: case 0x22:  // 45 degrees down
            if (u8(side - 2) > 1) return false;
            Set(out, CellCoord(cx), CellCoord(cy), kCell, kCell, 0x10000);
            break;
        case 0x30: case 0x32: case 0x34:  // gentle up, lower half
            if (u8(side - 1) > 1) return false;
            Set(out, CellCoord(cx), CellCoord(cy + 1), kCell, -kCell / 2, -0x8000);
            break;
        case 0x31: case 0x33: case 0x35:  // gentle up, upper half
            if (u8(side - 1) > 1) return false;
            Set(out, CellCoord(cx), (cy * 8 + 4) << 16, kCell, -kCell / 2, -0x8000);
            break;
        case 0x40: case 0x42: case 0x44:  // gentle down, upper half
            if (u8(side - 2) > 1) return false;
            Set(out, CellCoord(cx), CellCoord(cy), kCell, kCell / 2, 0x8000);
            break;
        case 0x41: case 0x43: case 0x45:  // gentle down, lower half
            if (u8(side - 2) > 1) return false;
            Set(out, CellCoord(cx), (cy * 8 + 4) << 16, kCell, kCell / 2, 0x8000);
            break;
        default:
            return false;
    }
    *type = 2;
    return true;
}

}  // namespace game
