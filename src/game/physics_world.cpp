// The physics world (0x03002020): boxes swept against the map's collision
// tiles, the level's edges and each other.
// Hand-converted from the ROM (0x08005a9c..0x08007224).
#include "game/display.hpp"
#include "game/physics.hpp"
#include "game/world.hpp"

namespace game {

namespace {
constexpr s32 kWhole = 0x10000;   // a whole move, 16.16
constexpr s32 kNearBody = 0x80;   // bodies further than this (in x + y pixels) are not tested

// The ROM's rounded 16.16 multiply (64-bit product, +0x8000, bits 16..47).
s32 MulRound16(s32 a, s32 b) { return s32((s64(a) * b + 0x8000) >> 16); }

s32 Abs(s32 v) { return v < 0 ? -v : v; }

// The map a body collides with: its layer's size in pixels.
void MapSize(const Body* b, s32* width, s32* height) {
    const BackgroundLayer* bg = gDisplay->map.layers[b->layer()];
    *width = bg->MapWidthBlocks() * 32;
    *height = bg->MapHeightBlocks() * 32;
}

// Bodies' sides as collision segments (16.16).
Segment TopEdge(const Body* o) { return {o->x << 8, o->y << 8, o->width << 16, 0, 0}; }
Segment BottomEdge(const Body* o) { return {o->x << 8, (o->y << 8) + (o->height << 16), o->width << 16, 0, 0}; }
Segment LeftEdge(const Body* o) { return {o->x << 8, o->y << 8, 0, o->height << 16, 0}; }
Segment RightEdge(const Body* o) { return {(o->x << 8) + (o->width << 16), o->y << 8, 0, o->height << 16, 0}; }
}  // namespace

// A moving edge of a body (16.16) and the segment it is tested against.
struct PhysicsWorld::Move {
    s32 x, y;    // the edge's start
    s32 ex, ey;  // to its end
    s32 mx, my;  // the movement
    Segment seg;
};

bool IntersectParallel(const void* move, SweepHit* out);  // 0x08000108: veneer to 0x03002558 (src/engine/iwram.cpp)

// ---------------------------------------------------------------- lifetime

void PhysicsWorld::Create() { gPhysics = new PhysicsWorld; }

void PhysicsWorld::Destroy() {
    delete gPhysics;
    gPhysics = nullptr;
}

PhysicsWorld::PhysicsWorld() : pool_(BlockPool::Create(0x20, 64, false)) {}

PhysicsWorld::~PhysicsWorld() {
    static_cast<BlockPool*>(pool_)->Destroy();
    pool_ = nullptr;
}

Body* PhysicsWorld::CreateBody(Fixed x, Fixed y, u8 width, u8 height, u8 layer) {
    Body* b = static_cast<Body*>(static_cast<BlockPool*>(pool_)->Alloc());
    if (!b) return nullptr;
    b->x = x;
    b->y = y;
    b->vx = 0;
    b->vy = 0;
    b->width = width;
    b->height = height;
    b->flags = (layer & 3) | Body::kDefault;
    b->mass = Body::kImmovable;
    b->carryVx = 0;
    b->carryVy = 0;
    bodies_[count_++] = b;
    return b;
}

void PhysicsWorld::DestroyBody(Body* body) {
    s32 i = -1;  // (not found: the ROM then overwrites the slot before the table)
    for (s32 n = 0; n < count_; ++n) {
        if (bodies_[n] == body) {
            i = n;
            break;
        }
    }
    --count_;
    bodies_[i] = bodies_[count_];
    static_cast<BlockPool*>(pool_)->Free(body);
}

// ---------------------------------------------------------------- intersection

bool PhysicsWorld::Intersect(const Move* m, SweepHit* hit) {
    const Segment& s = m->seg;
    if ((s.dx >> 8) * (m->ey >> 8) + (-m->ex >> 8) * (s.dy >> 8) == 0) return IntersectParallel(m, hit);
    return IntersectSloped(m, hit);
}

bool PhysicsWorld::IntersectSloped(const Move* m, SweepHit* hit) {
    const Segment& s = m->seg;
    auto barely = [](s32 v) { return u32(v + 7) <= 14; };

    // When the moving edge's two ends cross the segment's line.
    const s32 nx = s.dy >> 8, ny = -s.dx >> 8;
    const s32 across = (m->mx >> 8) * nx + (m->my >> 8) * ny;
    if (barely(across)) return false;
    // 1.0 is 0x10000: the ROM divides by a quarter of `across` (SWI 6).
    s32 inv = 0x40000000 / (across >> 2);
    s32 a = -MulRound16(((m->x - s.x) >> 8) * nx + ((m->y - s.y) >> 8) * ny, inv);
    s32 b = -MulRound16(((m->x - s.x + m->ex) >> 8) * nx + ((m->y - s.y + m->ey) >> 8) * ny, inv);
    s32 lo = a < b ? a : b, hi = a < b ? b : a;
    if (lo > kWhole || hi < 0) return false;

    // When the segment's two ends cross the moving edge's line.
    const s32 ex = m->ey >> 8, ey = -m->ex >> 8;
    const s32 across2 = (m->mx >> 8) * ex + (m->my >> 8) * ey;
    if (barely(across2)) return false;
    inv = 0x40000000 / (across2 >> 2);
    s32 c = MulRound16(((s.x - m->x) >> 8) * ex + ((s.y - m->y) >> 8) * ey, inv);
    s32 d = MulRound16(((s.x - m->x + s.dx) >> 8) * ex + ((s.y - m->y + s.dy) >> 8) * ey, inv);
    s32 lo2 = c < d ? c : d, hi2 = c < d ? d : c;
    if (lo > hi2 || lo2 > hi) return false;

    if (lo < lo2) lo = lo2;
    if (hi2 < hi) hi = hi2;
    if (lo > kWhole || hi < 0) return false;
    if (lo < 0) lo = 0;
    hit->t = lo;

    // Where the edge stops: on the segment's line under its lower end.
    const s32 x = m->x + (lo >> 8) * (m->mx >> 8);
    s32 u = (s.slope < 0 ? x + m->ex : x) - s.x;
    if (u > s.dx) u = s.dx;
    if (u < 0) u = 0;
    hit->x = x;
    hit->y = MulRound16(u, s.slope) + s.y - m->ey;
    // Only if that is within 4 pixels of where the move would have put it.
    const s32 y = m->y + (lo >> 8) * (m->my >> 8);
    return y - hit->y <= 0x40000 && hit->y - y <= 0x40000;
}

void PhysicsWorld::Slide(const Body* body, SweepHit* hit, const Segment* s) {
    if (s->dx == 0) {  // a wall: keep falling or rising
        hit->slideX = 0;
        hit->slideY = body->vy << 8;
    } else {           // a floor or ceiling: follow its slope
        hit->slideX = body->vx << 8;
        hit->slideY = body->vx * (s->slope >> 8);
    }
}

// ---------------------------------------------------------------- sweeps
// Each sweep tests the body's leading edge, moving by t of its velocity,
// against the map cells it passes over, the solid bodies near it and the
// level's edge on that side, and keeps the earliest hit.

void PhysicsWorld::SweepDown(Body* b, SweepHit* hit, s32 t) {
    const s32 mx = (t >> 8) * b->vx >> 8, my = (t >> 8) * b->vy >> 8;
    const s32 bottom = b->y + (b->height << 8);
    s32 row0 = bottom >> 11, row1 = (bottom + my) >> 11;
    s32 col0 = b->vx < 1 ? b->x + mx : b->x;
    s32 col1 = (b->vx < 1 ? b->x : b->x + mx) + (b->width << 8);
    col0 >>= 11;
    col1 = (col1 - 1) >> 11;
    s32 mapW, mapH;
    MapSize(b, &mapW, &mapH);
    if (row0 < 0) row0 = 0;
    if (row1 >= mapH >> 3) row1 = (mapH - 1) >> 3;
    if (col0 < 0) col0 = 0;
    if (col1 >= mapW >> 3) col1 = (mapW - 1) >> 3;

    Move m{b->x << 8, bottom << 8, b->width << 16, 0, mx << 8, my << 8, {}};
    const TileQuery q{SweepHit::kDown, b};
    for (s32 row = row0; row <= row1; ++row) {
        for (s32 col = col0; col <= col1; ++col) {
            u32 type;
            SweepHit h;
            if (q.Find(&m.seg, &type, col, row) && Intersect(&m, &h) && h.t < hit->t) {
                hit->x = h.x;
                hit->y = h.y - (b->height << 16);
                hit->t = h.t;
                hit->hit = 1;
                hit->side = type;
                Slide(b, hit, &m.seg);
                hit->kind = SweepHit::kTile;
            }
        }
    }

    if (b->flags & Body::kHitsBodies) {
        for (s32 i = 0; i < count_; ++i) {
            Body* o = bodies_[i];
            if (o == b || !(o->flags & Body::kSolid)) continue;
            if (b->y + (b->height << 8) > o->y) continue;  // only bodies below
            if ((Abs(o->y - b->y) + Abs(o->x - b->x)) >> 8 > kNearBody) continue;
            m.seg = TopEdge(o);
            SweepHit h;
            if (Intersect(&m, &h) && h.t <= hit->t) {
                hit->x = h.x;
                hit->y = h.y - (b->height << 16);
                hit->t = h.t;
                hit->hit = 1;
                hit->side = SweepHit::kDown;
                hit->slideX = b->vx << 8;
                hit->slideY = 0;
                hit->kind = SweepHit::kBody;
                hit->other = o;
            }
        }
    }

    const s32 limit = (b->flags & Body::kLevelBounds) ? gLevelBottom : mapH;
    if (!(b->flags & Body::kNoLevelEdge)) {
        const s32 room = (limit << 8) - b->y - (b->height << 8);
        if (room < my) {
            const s32 r = (room << 8) / my;
            const s32 th = (t >> 8) * r;
            if (th < hit->t >> 8) {  // (the ROM compares against t / 256)
                hit->t = th;
                hit->x = (b->x << 8) + mx * r;
                hit->y = (limit - b->height) << 16;
                hit->slideX = b->vx << 8;
                hit->slideY = 0;
                hit->hit = 1;
                hit->side = SweepHit::kDown;
                hit->kind = SweepHit::kLevelEdge;
            }
        }
    }
}

void PhysicsWorld::SweepUp(Body* b, SweepHit* hit, s32 t) {
    const s32 mx = (t >> 8) * b->vx >> 8, my = (t >> 8) * b->vy >> 8;
    s32 row0 = b->y >> 11, row1 = (b->y + my) >> 11;
    s32 col0 = b->vx < 1 ? b->x + mx : b->x;
    s32 col1 = (b->vx < 1 ? b->x : b->x + mx) + (b->width << 8);
    col0 >>= 11;
    col1 = (col1 - 1) >> 11;
    s32 mapW, mapH;
    MapSize(b, &mapW, &mapH);
    if (row1 < 0) row1 = 0;
    if (row0 >= mapH >> 3) row0 = (mapH - 1) >> 3;
    if (col0 < 0) col0 = 0;
    if (col1 >= mapW >> 3) col1 = (mapW - 1) >> 3;

    Move m{b->x << 8, b->y << 8, b->width << 16, 0, mx << 8, my << 8, {}};
    const TileQuery q{SweepHit::kUp, b};
    for (s32 row = row0; row >= row1; --row) {
        for (s32 col = col0; col <= col1; ++col) {
            u32 type;
            SweepHit h;
            if (q.Find(&m.seg, &type, col, row) && Intersect(&m, &h) && h.t < hit->t) {
                hit->x = h.x;
                hit->y = h.y;
                hit->t = h.t;
                hit->hit = 1;
                hit->side = type;
                Slide(b, hit, &m.seg);
                hit->kind = SweepHit::kTile;
            }
        }
    }

    if (b->flags & Body::kHitsBodies) {
        for (s32 i = 0; i < count_; ++i) {
            Body* o = bodies_[i];
            if (o == b || !(o->flags & Body::kSolid)) continue;
            if (o->y + (o->height << 8) > b->y) continue;  // only bodies above
            if ((Abs(o->y - b->y) + Abs(o->x - b->x)) >> 8 > kNearBody) continue;
            m.seg = BottomEdge(o);
            SweepHit h;
            if (Intersect(&m, &h) && h.t <= hit->t) {
                hit->x = h.x;
                hit->y = h.y;
                hit->t = h.t;
                hit->hit = 1;
                hit->side = SweepHit::kUp;
                hit->slideX = b->vx << 8;
                hit->slideY = 0;
                hit->other = o;
                hit->kind = SweepHit::kBody;
            }
        }
    }

    const s32 limit = (b->flags & Body::kLevelBounds) ? gLevelTop : 0;
    if (!(b->flags & Body::kNoLevelEdge)) {
        const s32 room = b->y - (limit << 8);
        if (room < -my) {
            const s32 r = (room << 8) / -my;
            const s32 th = (t >> 8) * r;
            if (th < hit->t >> 8) {
                hit->t = th;
                hit->x = (b->x << 8) + mx * r;
                hit->y = limit << 16;
                hit->slideX = b->vx << 8;
                hit->slideY = 0;
                hit->hit = 1;
                hit->side = SweepHit::kUp;
                hit->kind = SweepHit::kLevelEdge;
            }
        }
    }
}

void PhysicsWorld::SweepRight(Body* b, SweepHit* hit, s32 t) {
    const s32 mx = (t >> 8) * b->vx >> 8, my = (t >> 8) * b->vy >> 8;
    const s32 right = b->x + (b->width << 8);
    s32 col0 = right >> 11, col1 = (right + mx) >> 11;
    s32 row0 = b->vy < 1 ? b->y + my : b->y;
    s32 row1 = (b->vy < 1 ? b->y : b->y + my) + (b->height << 8);
    row0 >>= 11;
    row1 = (row1 - 1) >> 11;
    s32 mapW, mapH;
    MapSize(b, &mapW, &mapH);
    if (row0 < 0) row0 = 0;
    if (row1 >= mapH >> 3) row1 = (mapH - 1) >> 3;
    if (col0 < 0) col0 = 0;
    if (col1 >= mapW >> 3) col1 = (mapW - 1) >> 3;

    Move m{right << 8, b->y << 8, 0, b->height << 16, mx << 8, my << 8, {}};
    const TileQuery q{SweepHit::kRight, b};
    for (s32 col = col0; col <= col1; ++col) {
        for (s32 row = row0; row <= row1; ++row) {
            u32 type;
            SweepHit h;
            if (q.Find(&m.seg, &type, col, row) && Intersect(&m, &h) && h.t < hit->t) {
                hit->x = h.x - (b->width << 16);
                hit->y = h.y;
                hit->t = h.t;
                hit->hit = 1;
                hit->side = type;
                Slide(b, hit, &m.seg);
                hit->kind = SweepHit::kTile;
            }
        }
    }

    if (b->flags & Body::kHitsBodies) {
        for (s32 i = 0; i < count_; ++i) {
            Body* o = bodies_[i];
            if (o == b || !(o->flags & Body::kSolid)) continue;
            if (b->x + (b->width << 8) > o->x) continue;  // only bodies to the right
            if ((Abs(o->y - b->y) + Abs(o->x - b->x)) >> 8 > kNearBody) continue;
            m.seg = LeftEdge(o);
            SweepHit h;
            if (Intersect(&m, &h) && h.t <= hit->t) {
                hit->x = h.x - (b->width << 16);
                hit->y = h.y;
                hit->t = h.t;
                hit->hit = 1;
                hit->side = SweepHit::kRight;
                hit->slideX = 0;
                hit->slideY = b->vy << 8;
                hit->kind = SweepHit::kBody;
                hit->other = o;
            }
        }
    }

    const s32 limit = (b->flags & Body::kLevelBounds) ? gLevelRight : mapW;
    if (!(b->flags & Body::kNoLevelEdge)) {
        const s32 room = (limit << 8) - b->x - (b->width << 8);
        if (room < mx) {
            const s32 r = (room << 8) / mx;
            const s32 th = (t >> 8) * r;
            if (th < hit->t >> 8) {
                hit->t = th;
                hit->x = (limit - b->width) << 16;
                hit->y = (b->y << 8) + my * r;
                hit->slideX = 0;
                hit->slideY = b->vy << 8;
                hit->hit = 1;
                hit->side = SweepHit::kRight;
                hit->kind = SweepHit::kLevelEdge;
            }
        }
    }
}

void PhysicsWorld::SweepLeft(Body* b, SweepHit* hit, s32 t) {
    const s32 mx = (t >> 8) * b->vx >> 8, my = (t >> 8) * b->vy >> 8;
    s32 col0 = b->x >> 11, col1 = (b->x + mx) >> 11;
    s32 row0 = b->vy < 1 ? b->y + my : b->y;
    s32 row1 = (b->vy < 1 ? b->y : b->y + my) + (b->height << 8);
    row0 >>= 11;
    row1 = (row1 - 1) >> 11;
    s32 mapW, mapH;
    MapSize(b, &mapW, &mapH);
    if (row0 < 0) row0 = 0;
    if (row1 >= mapH >> 3) row1 = (mapH - 1) >> 3;
    if (col1 < 0) col1 = 0;
    if (col0 >= mapW >> 3) col0 = (mapW - 1) >> 3;

    Move m{b->x << 8, b->y << 8, 0, b->height << 16, mx << 8, my << 8, {}};
    const TileQuery q{SweepHit::kLeft, b};
    for (s32 col = col0; col >= col1; --col) {
        for (s32 row = row0; row <= row1; ++row) {
            u32 type;
            SweepHit h;
            if (q.Find(&m.seg, &type, col, row) && Intersect(&m, &h) && h.t < hit->t) {
                hit->x = h.x;
                hit->y = h.y;
                hit->t = h.t;
                hit->hit = 1;
                hit->side = type;
                Slide(b, hit, &m.seg);
                hit->kind = SweepHit::kTile;
            }
        }
    }

    if (b->flags & Body::kHitsBodies) {
        for (s32 i = 0; i < count_; ++i) {
            Body* o = bodies_[i];
            if (o == b || !(o->flags & Body::kSolid)) continue;
            if (o->x + (o->width << 8) > b->x) continue;  // only bodies to the left
            if ((Abs(o->y - b->y) + Abs(o->x - b->x)) >> 8 > kNearBody) continue;
            m.seg = RightEdge(o);
            SweepHit h;
            if (Intersect(&m, &h) && h.t <= hit->t) {
                hit->x = h.x;
                hit->y = h.y;
                hit->t = h.t;
                hit->hit = 1;
                hit->side = SweepHit::kLeft;
                hit->slideX = 0;
                hit->slideY = b->vy << 8;
                hit->kind = SweepHit::kBody;
                hit->other = o;
            }
        }
    }

    const s32 limit = (b->flags & Body::kLevelBounds) ? gLevelLeft : 0;
    if (!(b->flags & Body::kNoLevelEdge)) {
        const s32 room = b->x - (limit << 8);
        if (room < -mx) {
            const s32 r = (room << 8) / -mx;
            const s32 th = (t >> 8) * r;
            if (th < hit->t >> 8) {
                hit->t = th;
                hit->x = limit << 16;
                hit->y = (b->y << 8) + my * r;
                hit->slideX = 0;
                hit->slideY = b->vy << 8;
                hit->hit = 1;
                hit->side = SweepHit::kLeft;
                hit->kind = SweepHit::kLevelEdge;
            }
        }
    }
}

// ---------------------------------------------------------------- moving

void PhysicsWorld::Contact(SweepHit* hit, Body* me, Body* other, s32 t, bool transfer) {
    static const u8 kOpposite[4] = {SweepHit::kDown, SweepHit::kLeft, SweepHit::kUp, SweepHit::kRight};
    if (me->mass != Body::kImmovable && hit->side == SweepHit::kDown) me->standingOn = other;
    if (other->mass != Body::kImmovable && kOpposite[hit->side] == SweepHit::kDown) other->standingOn = me;

    if (other->mass != Body::kImmovable) {
        // An immovable body pushes the other out of its way.
        if (me->mass == Body::kImmovable) {
            s16 dx = 0, dy = 0;
            if (hit->side == SweepHit::kRight || hit->side == SweepHit::kLeft) dx = s16((t >> 8) * me->vx >> 8);
            else dy = s16((t >> 8) * me->vy >> 8);
            MoveBody(other, dx, dy, true);
        }
        // Momentum: the other gets at least its share of this body's velocity.
        if (transfer) {
            s32 share;
            if (me->mass == Body::kImmovable) share = 0;
            else if (me->mass + other->mass == 0) share = 0x8000;
            else share = ((me->mass << 8) / (me->mass + other->mass)) << 8;
            const s32 vx = me->vx * (share >> 8) >> 8;
            const s32 vy = (share >> 8) * me->vy >> 8;
            switch (hit->side) {
            case SweepHit::kRight: if (other->vx < vx) other->vx = s16(vx); break;
            case SweepHit::kLeft:  if (vx < other->vx) other->vx = s16(vx); break;
            case SweepHit::kUp:    if (vy < other->vy) other->vy = s16(vy); break;
            case SweepHit::kDown:  if (other->vy < vy) other->vy = s16(vy); break;
            }
        }
        if (me->mass == Body::kImmovable) return;
    }
    me->vx = s16(hit->slideX >> 8);
    me->vy = s16(hit->slideY >> 8);
}

void PhysicsWorld::Step(Body* b, bool pushed) {
    b->flags &= ~(Body::kContactMask | Body::kHitLevelEdge);
    s32 left = kWhole;
    s32 mx = b->vx << 8, my = b->vy << 8;
    for (s32 pass = 0;; ) {
        if (mx == 0 && my == 0) return;
        SweepHit hit;
        hit.x = (b->x << 8) + mx;
        hit.y = (b->y << 8) + my;
        hit.slideX = b->vx << 8;
        hit.slideY = b->vy << 8;
        if (!(b->flags & Body::kGhost)) {
            if (b->vy > 0) SweepDown(b, &hit, left);
            else if (b->vy < 0) SweepUp(b, &hit, left);
            if (b->vx > 0) SweepRight(b, &hit, left);
            else if (b->vx < 0) SweepLeft(b, &hit, left);
        }
        left -= hit.t;
        b->x = hit.x >> 8;
        b->y = hit.y >> 8;
        if (hit.hit && hit.kind == SweepHit::kBody) {
            Contact(&hit, b, hit.other, left, !pushed);
        } else {
            b->vx = s16(hit.slideX >> 8);
            b->vy = s16(hit.slideY >> 8);
        }
        if (hit.hit) {
            switch (hit.side) {
            case SweepHit::kUp: b->flags |= Body::kBlockedUp; break;
            case SweepHit::kRight: b->flags |= Body::kBlockedRight; break;
            case SweepHit::kDown: b->flags |= Body::kOnGround; break;
            case SweepHit::kLeft: b->flags |= Body::kBlockedLeft; break;
            }
            if (hit.kind == SweepHit::kLevelEdge) b->flags |= Body::kHitLevelEdge;
        }
        // At most three passes, sliding along what was hit with the rest of the move.
        if (++pass > 2 || !hit.hit || left <= 0x1000) return;
        mx = (left >> 8) * b->vx;
        my = b->vy * (left >> 8);
    }
}

bool PhysicsWorld::MoveBody(Body* b, s16 dx, s16 dy, bool keepFlag) {
    const u16 flags = b->flags;
    const s16 vx = b->vx, vy = b->vy;
    const Fixed x = b->x, y = b->y;
    const s32 mass = b->mass;
    b->vx = dx;
    b->vy = dy;
    b->mass = keepFlag ? Body::kImmovable : 0;
    Step(b, true);
    const bool blocked = (b->flags & Body::kContactMask) != 0;
    if (blocked) {
        b->x = x;
        b->y = y;
    }
    b->mass = mass;
    b->vx = vx;
    b->vy = vy;
    // The ROM restores the flags through a byte: bits 10 and up end cleared.
    b->flags = (b->flags & 3) | (flags & 0x3fc);
    return !blocked;
}

void PhysicsWorld::Update() {
    for (s32 i = 0; i < count_; ++i) bodies_[i]->standingOn = nullptr;
    for (s32 i = 0; i < count_; ++i) {
        Body* b = bodies_[i];
        if (b->flags & Body::kPaused) continue;
        b->x += b->carryVx;  // ride what it stood on last frame
        b->y += b->carryVy;
        Step(b, false);
    }
    for (s32 i = 0; i < count_; ++i) {
        Body* b = bodies_[i];
        if (const Body* under = b->standingOn) {
            b->carryVx = under->vx;
            b->carryVy = under->vy;
        } else {
            b->carryVx = 0;
            b->carryVy = 0;
        }
        b->standingOn = nullptr;
    }
}

// ---------------------------------------------------------------- resizing

bool PhysicsWorld::FitWidth(Body* b, Fixed x, s16 width) {
    SweepHit hit;
    if (x < b->x) {  // grow to the left as far as there is room
        b->vx = s16(x - b->x);
        b->vy = 0;
        hit.x = (b->x + b->vx) << 8;
        hit.y = b->y << 8;
        if (b->vx != 0) SweepLeft(b, &hit, kWhole);
        const Fixed old = b->x;
        b->x = hit.x >> 8;
        b->width = u8(b->width + ((old - b->x) >> 8));
    }
    const s32 grow = width - b->width;
    b->vx = s16(grow << 8);
    b->vy = 0;
    hit = SweepHit();
    if (u8(grow) != 0) SweepRight(b, &hit, kWhole);
    if (hit.hit) {
        // Blocked on the right: move left by what is missing, if there is room.
        const s32 over = ((width - b->width) << 16) - (hit.x - (b->x << 8));
        if (over > 0) {
            hit = SweepHit();
            b->vy = 0;
            b->vx = s16(-over >> 8);
            hit.x = (b->x + b->vx) << 8;
            hit.y = (b->y + b->vy) << 8;
            if (u16(-over >> 8) != 0) SweepLeft(b, &hit, kWhole);
            if (hit.hit) return false;
            b->x = hit.x >> 8;
        }
    }
    b->width = u8(width);
    return true;
}

bool PhysicsWorld::FitHeight(Body* b, Fixed y, s16 height) {
    SweepHit hit;
    if (y < b->y) {  // grow upwards as far as there is room
        b->vx = 0;
        b->vy = s16(y - b->y);
        hit.x = b->x << 8;
        hit.y = (b->y + b->vy) << 8;
        if (b->vy != 0) SweepUp(b, &hit, kWhole);
        const Fixed old = b->y;
        b->y = hit.y >> 8;
        b->height = u8(b->height + ((old - b->y) >> 8));
    }
    b->vx = 0;
    const s32 grow = height - b->height;
    b->vy = s16(grow << 8);
    hit = SweepHit();
    if (u8(grow) != 0) SweepDown(b, &hit, kWhole);
    if (hit.hit) {
        const s32 over = ((height - b->height) << 16) - (hit.y - (b->y << 8));
        if (over > 0) {
            hit = SweepHit();
            b->vy = s16(-over >> 8);
            b->vx = 0;
            hit.x = (b->x + b->vx) << 8;
            hit.y = (b->y + b->vy) << 8;
            if (u16(-over >> 8) != 0) SweepUp(b, &hit, kWhole);
            if (hit.hit) return false;
            b->y = hit.y >> 8;
        }
    }
    b->height = u8(height);
    return true;
}

bool PhysicsWorld::ResizeBody(Body* b, Fixed x, Fixed y, s32 width, s32 height) {
    const Body saved = *b;
    // Shrink to the part of the old box inside the new one...
    s32 d = x - b->x;
    if (d > 0) {
        b->x += d;
        b->width = u8(((b->width << 8) - d) >> 8);
    }
    d = y - b->y;
    if (d > 0) {
        b->y += d;
        b->height = u8(((b->height << 8) - d) >> 8);
    }
    d = (b->x + (b->width << 8)) - (x + (width << 8));
    if (d > 0) b->width = u8(((b->width << 8) - d) >> 8);
    d = (b->y + (b->height << 8)) - (y + (height << 8));
    if (d > 0) b->height = u8(((b->height << 8) - d) >> 8);
    // ...then grow it, sweeping each side out.
    if (FitWidth(b, x, s16(width)) && FitHeight(b, y, s16(height))) {
        b->vx = saved.vx;
        b->vy = saved.vy;
        return true;
    }
    *b = saved;
    return false;
}

PhysicsWorld* gPhysics = nullptr;  // 0x03002020
}  // namespace game
