// The level map (0x0805b9dc..0x0805c8a0), the display's map functions
// (0x0805c8a0..0x0805cfa8) and the map's collision helpers. The collision
// helpers (ClipMove .. ResolveBoxes) are never called: the game does its own
// tile tests in the physics code.
#include "game/display.hpp"
#include "game/screen.hpp"

namespace game {

// Compressed resources (0x08066700.., converted with that range).
s32 BiosDiv(s32 num, s32 den);                       // 0x08067190: SWI 6
void ClearStep(Entity::Position* p);                 // 0x0806a020: {0, 0}
void RefreshLayerState(const void* state);          // 0x080625cc

u8 gMapLoaded;  // 0x03002134: 1 while a LevelMap exists

namespace {
inline s32 Abs(s32 v) { return v < 0 ? -v : v; }
}

// ---------------------------------------------------------------------------
// LevelMap

LevelMap::LevelMap(u32 mode, u32 level, s32 left, s32 top)  // 0x0805ba08
    : attributes_(nullptr), placedCount_(0), placed_(nullptr) {
    resource_ = resource2_ = nullptr;
    header_ = nullptr;
    display_ = gDisplay;
    gMapLoaded = 1;
    display_->LoadMap(mode, level, left, top, true);

    layer_ = 0;
    level_ = level;
    resource_ = static_cast<const u8*>(GetResource(display_->mode));  // 0x08061898
    resource2_ = resource_;
    // The resource starts with a table of offsets to each level's header at +0xc.
    header_ = resource_ + reinterpret_cast<const u32*>(resource_ + 0xc)[level_];
    layer_ = header_[2];
    // One 0x30-byte record per layer from +0x1c; its first byte holds two flag bits.
    for (u32 i = 0; i < header_[0]; ++i) layerFlags_[i] = header_[0x1c + i * 0x30] & 3;

    // Copy the attribute table (decompressing it if needed) after a u32 size.
    if (u32 offset = *reinterpret_cast<const u32*>(header_ + 0xc)) {
        const void* src = resource_ + offset;
        bool compressed = CompressionType(src) != 3;
        u32 size = (compressed ? DecompressedSize(src) : *static_cast<const u32*>(src)) + 4;
        u32* copy = static_cast<u32*>(TrackedAlloc(size));
        if (compressed) {
            copy[0] = size;
            Decompress(src, copy + 1);
        } else {
            CopyIfDifferent(copy, src, size);
        }
        attributes_ = copy;
    }

    // One entry per object the tile map places.
    const u8* table = Map()->objects;
    if (!table) return;
    placedCount_ = table[0];
    if (placedCount_ == 0) return;
    placed_ = static_cast<Placed*>(TrackedAlloc(placedCount_ * sizeof(Placed)));
    for (s32 i = 0; i < placedCount_; ++i) placed_[i] = Placed{nullptr, nullptr, 0};
    const u8* record = *reinterpret_cast<const u8* const*>(table + 4);
    for (s32 i = 0; i < placedCount_; ++i, record += 8) placed_[i] = Placed{table, record, u32(i)};
}

LevelMap::~LevelMap() {  // 0x0805bc20
    if (attributes_) operator delete(attributes_);
    if (placedCount_ > 0 && placed_) TrackedFree(placed_);  // 0x080526e8
    gMapLoaded = 0;
    display_->UnloadMap();
}

// Record i of the attribute table: four u16 values from +6 + 8i.
bool LevelMap::GetRecord(u32 i, Record* out) {  // 0x0805b9dc
    if (!attributes_) return false;
    const u16* src = reinterpret_cast<const u16*>(reinterpret_cast<const u8*>(attributes_) + i * 8 + 6);
    for (int k = 0; k < 4; ++k) out->v[k] = src[k];
    out->kind = 2;
    return true;
}

u16 LevelMap::RecordCount() {  // 0x0805bd5c
    if (!attributes_) return 0;
    const u8* p = reinterpret_cast<const u8*>(attributes_);
    return u16(p[4] | p[5] << 8);
}

// The placed object whose record's block position (bytes 6, 7, in 32-pixel
// blocks) is (x, y).
LevelMap::Placed* LevelMap::FindPlaced(s32 x, s32 y) {  // 0x0805bc68
    for (s32 i = 0; i < placedCount_; ++i) {
        const u8* r = placed_[i].record;
        if (r[6] * 32 == x && r[7] * 32 == y) return &placed_[i];
    }
    return nullptr;
}

void LevelMap::RefreshLayers() {  // 0x0805bd94
    for (u32 i = 0; i < header_[0]; ++i) RefreshLayerState(Layer(i)->state());  // 0x080625cc
}

// ---------------------------------------------------------------------------
// Collision helpers

// Shorten one axis of a move so that it stops in front of the first solid
// tile (attribute != 0) on the line it travels, or at the map's edge. The
// other coordinate follows the line, sampled every 8 pixels.
static void ClipAxis(Display* display, s32 along0, Fixed alongDelta, s32 across0,
                     Fixed acrossDelta, s32 limit, bool vertical, Fixed* out) {
    s32 a0 = along0 >> 8;
    s32 a1 = (along0 + alongDelta) >> 8;
    s32 slope = BiosDiv(Abs(acrossDelta), Abs(alongDelta));
    if ((acrossDelta ^ alongDelta) < 0) slope = -slope;
    auto solid = [&](s32 a) {
        Fixed c = ((across0 >> 8) + ((slope * (a - a0)) >> 8)) << 8;
        Entity::Position p = vertical ? Entity::Position{c, a << 8} : Entity::Position{a << 8, c};
        return display->TileAttribute(p) != 0;
    };
    if (alongDelta > 0) {
        for (s32 a = a0; a <= a1; a = (a | 7) + 1) {
            if (a >= limit) { *out = (limit - a0 - 1) << 8; return; }
            if (solid(a)) { *out = (a - a0 - 1) << 8; return; }
        }
    } else if (alongDelta < 0) {
        if (a0 < a1) return;
        if (a0 < 0) { *out = -a0 << 8; return; }
        for (s32 a = a0; a >= a1; a = (a & ~7) - 1) {
            if (a < 0) { *out = -a0 << 8; return; }
            if (solid(a)) { *out = (a - a0 + 1) << 8; return; }
        }
    }
}

void LevelMap::ClipMove(const Entity::Position& pos, Entity::Position* delta) {  // 0x0805be5c
    const u8* map = *static_cast<const u8* const*>(OwnLayer()->state());
    s32 width = map[0] * 32, height = map[1] * 32;
    ClipAxis(gDisplay, pos.y, delta->y, pos.x, delta->x, height, true, &delta->y);
    ClipAxis(gDisplay, pos.x, delta->x, pos.y, delta->y, width, false, &delta->x);
}

u32 LevelMap::TileFlags(const Entity::Position& p, const u32* table) {  // 0x0805c0e8
    if (p.x < 0 || p.y < 0) return 0x10;
    return table[display_->TileAttribute(p)];
}

void LevelMap::ClampAxes(const Entity::Position& pos, Entity::Position* delta, u32 axes,  // 0x0805c12c
                         const Entity::Position& limit) {
    if (axes & 1) SnapAxis(&pos.x, &delta->x, &limit.x);
    if (axes & 2) SnapAxis(&pos.y, &delta->y, &limit.y);
}

// Shorten a move to end on the 8-pixel cell boundary it reaches (or at 0),
// then limit it to |limit|.
void LevelMap::SnapAxis(const Fixed* pos, Fixed* delta, const Fixed* limit) {  // 0x0805c164
    Fixed d = *delta;
    if (d != 0) {
        Fixed end = *pos + d;
        if (end < 0)
            d = 1 - *pos;
        else if (d <= 0)
            d += 0x800 - (end & 0x7ff);
        else
            d -= (end & 0x7ff) + 1;
        *delta = d;
    }
    if (Abs(*limit) < Abs(*delta)) *delta = *limit;
}

u8 LevelMap::CellDistance(const Fixed* a, const Fixed* b) {  // 0x0805c1e8
    return u8(Abs(((*b + 0x800) >> 11) - ((*a + 0x800) >> 11)));
}

// The axes to test, in order, for a move: nothing if it stays in its cell;
// otherwise 0 (both), then 2 (y) and/or 1 (x), then 3 when both change.
s32 LevelMap::AxisOrder(u32* out, const Entity::Position& pos, const Entity::Position& delta) {  // 0x0805c20c
    Entity::Position end{pos.x + delta.x, pos.y + delta.y};
    u8 dx = CellDistance(&pos.x, &end.x);
    u8 dy = CellDistance(&pos.y, &end.y);
    s32 n = 0;
    if ((dx != 0) + (dy != 0) <= 0) return 0;
    out[n++] = 0;
    if (dy) out[n++] = 2;
    if (dx) {
        out[n++] = 1;
        if (dy) out[n++] = 3;
    }
    return n;
}

// The OR of the flags of the tiles under a box: with outline, along its top
// and sides every 8 pixels and along its bottom; otherwise its two bottom
// corners only.
u32 LevelMap::ProbeBox(const Entity::Position& pos, s32 w, s32 h, const u32* table, bool outline) {  // 0x0805c2a4
    Probe points[32];
    s32 n = 0;
    s32 x = pos.x >> 8, y = pos.y >> 8;
    if (outline) {
        for (s32 dx = 0; dx <= w; dx += 8) points[n++] = Probe{x + dx, y, 0};
        for (s32 dy = 8; dy < h; dy += 8) {
            points[n++] = Probe{x, y + dy, 0};
            points[n++] = Probe{x + w, y + dy, 0};
        }
        s32 bottom = 8;
        while (bottom < h) bottom += 8;
        for (s32 dx = 0; dx <= w; dx += 8) points[n++] = Probe{x + dx, y + bottom, 1};
    } else {
        points[n++] = Probe{x, y + h, 1};
        points[n++] = Probe{x + w, y + h, 1};
    }
    return ProbeFlags(points, n, table);
}

// Outside the map counts as 0x10; flag 0x8000 (floor only) counts only for
// points on the box's bottom.
u32 LevelMap::ProbeFlags(const Probe* points, s32 n, const u32* table) {  // 0x0805c594
    u32 flags = 0;
    for (s32 i = 0; i < n; ++i) {
        const u8* map = *static_cast<const u8* const*>(OwnLayer()->state());
        Fixed w = (map[0] * 32) << 8, h = (map[1] * 32) << 8;
        Entity::Position p{points[i].x << 8, points[i].y << 8};
        u32 f = (p.x < 0 || p.x >= w || p.y < 0 || p.y >= h) ? 0x10 : TileFlags(p, table);
        if ((f & 0x8000) && !points[i].bottom) f &= ~0x8000u;
        flags |= f;
    }
    return flags;
}

// Push a box (l, t, r, b) out of an obstacle box. The tries are, in order
// (table at 0x083db760): both axes, keeping the shorter push; x; y; both.
// Result bits: 1 pushed up, 8 pushed down, 2 pushed right, 4 pushed left;
// 0x80 once anything was resolved; 0x10 means no try separated the boxes.
u32 LevelMap::ResolveBoxes(Entity::Position* delta, const s16 box[4], const s16 ob[4], bool noSnap) {  // 0x0805c668
    static const u8 kOrder[4] = {3, 1, 2, 3};
    enum { L, T, R, B };
    u32 result = 0x10;
    Entity::Position step;
    for (int i = 0; i < 4; ++i) {
        u32 r = 0x10;
        u32 mask = kOrder[i];
        ClearStep(&step);
        if (mask & 2) {
            if (delta->y < 0) {
                if (!noSnap) {
                    step.y = (ob[B] - box[T] + 1) << 8;
                    r = 8;
                }
            } else {
                step.y = (ob[T] - box[B] - 1) << 8;
                r = 1;
            }
        }
        if ((mask & 1) && !noSnap) {
            if (delta->x < 0) {
                step.x = (ob[R] - box[L] + 1) << 8;
                r |= 2;
            } else {
                step.x = (ob[L] - box[R] - 1) << 8;
                r |= 4;
            }
            r &= ~0x10u;
        }
        if (i == 0) {
            if (Abs(step.x) > Abs(step.y)) {
                step.x = 0;
                r &= ~6u;
            } else {
                step.y = 0;
                r &= ~9u;
            }
        }
        if (step.x > 0x800) step.x = 0x800;
        if (step.x < -0x800) step.x = -0x800;
        if (step.y > 0x800) step.y = 0x800;
        if (step.y < -0x800) step.y = -0x800;
        s32 l = box[L] + (step.x >> 8), rr = box[R] + (step.x >> 8);
        s32 t = box[T] + (step.y >> 8), b = box[B] + (step.y >> 8);
        bool overlap = l <= ob[R] && rr >= ob[L] && t <= ob[B] && b >= ob[T];
        if (!overlap) {
            result = r;
            break;
        }
    }
    if (!(result & 0x10)) {
        delta->x += step.x;
        delta->y += step.y;
    }
    if (result) result |= 0x80;
    return result;
}

// ---------------------------------------------------------------------------
// BackgroundPicture

BackgroundPicture::BackgroundPicture(u32 mode, u32 level, s32 x, s32 y)  // 0x0805be20
    : LevelMap(mode, level, x, y) {}

BackgroundPicture::~BackgroundPicture() {}  // 0x0805be48

// ---------------------------------------------------------------------------
// BackgroundLayer: automatic scrolling

namespace {
inline u8& ScrollFlags(const void* state, int off) {
    return *(static_cast<u8*>(const_cast<void*>(state)) + off);
}
inline void SetSpeed(const void* state, int flagOff, int speedOff, Fixed v) {
    u8& f = ScrollFlags(state, flagOff);
    f &= ~2;
    if (v < 0) f |= 2;
    *reinterpret_cast<s16*>(static_cast<u8*>(const_cast<void*>(state)) + speedOff) = s16(Abs(v));
}
}  // namespace

void BackgroundLayer::EnableAutoScrollX() { ScrollFlags(state_, 0x18) |= 4; }  // 0x0805c8a8
void BackgroundLayer::EnableAutoScrollY() { ScrollFlags(state_, 0x1c) |= 4; }  // 0x0805c8b4
void BackgroundLayer::DisableAutoScrollX() { ScrollFlags(state_, 0x18) &= ~4; }  // 0x0805c8c0
void BackgroundLayer::DisableAutoScrollY() { ScrollFlags(state_, 0x1c) &= ~4; }  // 0x0805c8cc
void BackgroundLayer::SetAutoScrollSpeedX(Fixed v) { SetSpeed(state_, 0x18, 0x20, v); }  // 0x0805c8d8
void BackgroundLayer::SetAutoScrollSpeedY(Fixed v) { SetSpeed(state_, 0x1c, 0x22, v); }  // 0x0805c914

Fixed BackgroundLayer::AutoScrollSpeedX() const {  // 0x0805c950
    s32 v = *reinterpret_cast<const u16*>(static_cast<const u8*>(state_) + 0x20);
    return (ScrollFlags(state_, 0x18) & 2) ? -v : v;
}

Fixed BackgroundLayer::AutoScrollSpeedY() const {  // 0x0805c968
    s32 v = *reinterpret_cast<const u16*>(static_cast<const u8*>(state_) + 0x22);
    return (ScrollFlags(state_, 0x1c) & 2) ? -v : v;
}

void BackgroundLayer::StartAutoScroll(Fixed x, Fixed y) {  // 0x0805c984
    EnableAutoScrollX();
    EnableAutoScrollY();
    u8* st = static_cast<u8*>(const_cast<void*>(state_));
    *reinterpret_cast<s16*>(st + 0x1a) = s16(x >> 8);
    st[0x19] = u8(x);
    *reinterpret_cast<s16*>(st + 0x1e) = s16(y >> 8);
    st[0x1d] = u8(y);
}

void BackgroundLayer::Show() { EnableLayer(u8(index_)); }   // 0x0805c9b0
void BackgroundLayer::Hide() { DisableLayer(u8(index_)); }  // 0x0805c9bc

// ---------------------------------------------------------------------------
// Display: the map

s16 LayerX(u32 mode, u32 level, u16 x, u8 layer);  // 0x08061f7e
s16 LayerY(u32 mode, u32 level, u16 y, u8 layer);  // 0x08061f8c

void Display::ToLayerPosition(u8 layer, Entity::Position* p) {  // 0x0805cbb4
    u16 x = u16(u32(p->x) << 8 >> 16);
    u16 y = u16(u32(p->y) << 8 >> 16);
    p->x = s32(u16(LayerX(mode, level, x, layer))) << 8;
    p->y = s32(u16(LayerY(mode, level, y, layer))) << 8;
}

void Display::LoadMap(u32 mode_, u32 level_, s32 left, s32 top, bool redraw) {  // 0x0805c9c8
    mode = mode_;
    level = level_;
    if (loaded) UnloadMap();
    if (redraw) MemFill(reinterpret_cast<void*>(0x06000000), 0, 0x10000);  // all of BG VRAM  // 0x08050f40

    s16 w = TileMap::WidthOf(mode_, level_);  // 0x08062012
    s16 h = TileMap::HeightOf(mode_, level_);  // 0x08061fca
    if (left < 0) left = 0;
    else if (left >= w && w != -1) left = w - 1;
    if (top < 0) top = 0;
    else if (top >= h && h != -1) top = h - 1;
    map.left = s16(left);
    map.top = s16(top);
    map.stepX = 0;
    map.stepXFrac = 0;
    map.stepY = 0;
    map.stepYFrac = 0;
    map.Load(reinterpret_cast<u8*>(gTasks) + 4, mode_, level_);
    for (u32 i = 0; i < map.layerCount; ++i) map.layers[i] = new BackgroundLayer(map.layerData[i], i);
    loaded = 1;
}

void Display::UnloadMap() {  // 0x0805cab8
    if (!loaded) return;
    loaded = 0;
    map.Unload();
    for (u32 i = 0; i < map.layerCount; ++i) {
        if (map.layers[i]) {
            delete map.layers[i];
            map.layers[i] = nullptr;
        }
    }
    level = u32(-1);
}

Entity::Position Display::ScrollStep() const {  // 0x0805cb04
    s32 x = map.stepXFrac | map.stepX << 8;
    s32 y = map.stepYFrac | map.stepY << 8;
    if (map.stepSign & 1) x = -x;
    if (map.stepSign & 2) y = -y;
    return {x, y};
}

void Display::ScrollBy(const Entity::Position& step) {  // 0x0805cb3c
    s32 x = Abs(step.x), y = Abs(step.y);
    map.stepSign = (map.stepSign & ~1) | (step.x < 0);
    map.stepX = u16(u32(x) >> 8);
    map.stepXFrac = u8(x);
    map.stepSign = (map.stepSign & ~2) | (step.y < 0) << 1;
    map.stepY = u16(u32(y) >> 8);
    map.stepYFrac = u8(y);
}

u8 Display::TileAttribute(Fixed x, Fixed y) { return map.Attribute(x >> 8, y >> 8); }  // 0x0805cc04

void Display::SetScroll(Entity::Position* topLeft) {  // 0x0805cc20
    Map()->left = s16(u32(topLeft->x) >> 8);
    Map()->top = s16(u32(topLeft->y) >> 8);
    Map()->Scrolled();
}

void Display::RespawnRefresh() {  // 0x0805cc68
    if (!loaded) return;
    map.Draw();
    AnimateTiles(map.animation);  // 0x08061a24
}

// 0x0805cc8c, 0x0805ccf8, 0x0805cd8c, 0x0805cde0, 0x0805cdf8 and 0x0805ce18
// are unreferenced call helpers left behind by templates (each calls a
// function through a {delta, index, fn} member pointer); 0x0805cf78 calls
// slot 2 of its second argument with (first, fourth, third). 0x0805cfa0 /
// 0x0805cfa4 set and get a byte at +0.

Display* gDisplay = nullptr;  // 0x02000000 in the original (made by CreateSystems)

// The priority bits (BGxCNT bits 0-1) of a layer's control register.
u8 Display::Priority(const BackgroundLayer* bg) {
    const u8* state = static_cast<const u8*>(bg->state());
    return u8(*reinterpret_cast<const u16*>(state + 0xc) & 3);
}

// The map a layer shows: its first two bytes are its size in 32-pixel blocks.
// The layer's MapLayer (0x0802df70 reads its bytes 0 and 1).
u8 BackgroundLayer::MapWidthBlocks() const { return static_cast<const MapLayer*>(state_)->widthBlocks; }
u8 BackgroundLayer::MapHeightBlocks() const { return static_cast<const MapLayer*>(state_)->heightBlocks; }

// Slot 0 of the display's refresh part: Display::RespawnRefresh.
void RefreshDisplay() { gDisplay->RespawnRefresh(); }
}  // namespace game
