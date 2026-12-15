// The tile map engine (0x080618b8..0x08061be4, 0x08061ec8..0x08062630):
// loading a level's layers, collision blocks and animated tiles, the scroll
// limits and freeing it all again. The original is hand-written assembly whose
// helpers pass the map in r4, the level header in r5 and the pack in r8; here
// those are ordinary arguments.
#include "game/display.hpp"
#include "gba/hardware.hpp"

namespace game {

// Drawing a layer's tiles into its screen block (src/engine/tile_draw.cpp):
// one 8-pixel column or row at a pixel position.
void DrawLayerColumn(MapLayer* l, u32 x);       // 0x08062990
void DrawLayerRow(MapLayer* l, u32 y);          // 0x080627dc
void DrawLargeLayerColumn(MapLayer* l, u32 x);  // 0x08062d16: affine layers
// The level's map objects (src/engine/map_objects.cpp).
void  LoadMapObjects(TileMap* map, const u8* header, const u8* pack);  // 0x08062e58
void  FreeMapObjects(const u8* objects);                               // 0x08062e86

u8 gTileMapLoaded;  // 0x0300134c bit 0: a level is loaded

namespace {
void* const kStored = reinterpret_cast<void*>(3);

inline u32 Word(const u8* p, u32 off) { return *reinterpret_cast<const u32*>(p + off); }
inline u16 Half(const u8* p, u32 off) { return *reinterpret_cast<const u16*>(p + off); }

const u8* LevelHeader(const u8* pack, u32 level) { return pack + Word(pack, 0xc + level * 4); }

// A heap copy of a resource: decompressed, or DMA-copied when stored
// (0x08061912, 0x08061948, 0x08061b9e and 0x080622ae are this, inlined).
u8* LoadCopy(const u8* src) {
    void* p = DecompressToHeap(src);
    if (p != kStored) return static_cast<u8*>(p);
    u32 size = Word(src, 0);
    p = HeapAlloc(size);
    REG_DMA3DAD = reinterpret_cast<u32>(p);
    REG_DMA3SAD = reinterpret_cast<u32>(src + 4);
    REG_DMA3CNT = (size >> 1) | 0x80000000;  // 16-bit, now
    return static_cast<u8*>(p);
}

// ------------------------------------------------------------- collision

// 0x080618b8
void LoadAttributes(TileMap* map, const u8* header, const u8* pack) {
    if (!Word(header, 4)) {
        map->attributes = nullptr;
        return;
    }
    MapAttributes* a = static_cast<MapAttributes*>(HeapAlloc(sizeof(MapAttributes)));
    map->attributes = a;
    a->blockMap = LoadCopy(pack + Word(header, 4));         // 0x08061912
    a->blockAttributes = LoadCopy(pack + Word(header, 8));  // 0x08061948
    a->layer = header[2];
    const u8* rec = header + 0x1c + a->layer * 0x30;
    a->widthBlocks = rec[0x1c];
    a->heightBlocks = rec[0x1d];
}

// 0x080618f2
void FreeAttributes(TileMap* map) {
    if (MapAttributes* a = map->attributes) {
        HeapFree(a->blockMap);
        HeapFree(a->blockAttributes);
        HeapFree(a);
    }
}

// ----------------------------------------------------------- animated tiles

// 0x08061a8e: copy the tiles of a state's current frame into VRAM.
void ShowFrame(const TileAnimation* a, const TileAnimation::State& st, const TileAnimation::Source& src) {
    const u8* script = src.script;
    if (st.sequence >= script[0]) return;
    const u8* seq = script + Half(script, 8 + st.sequence * 2);
    if (st.frame >= seq[0]) return;
    const u16* f = reinterpret_cast<const u16*>(script + Half(seq, 2 + st.frame * 2));
    u32 base = 0x06000000 + a->charBase[st.layer];
    for (u32 n = *f++; n; --n, f += 2) {
        REG_DMA3SAD = reinterpret_cast<u32>(src.tiles + f[0]);
        REG_DMA3DAD = base + f[1] * 32;
        REG_DMA3CNT = 0x84000008;  // one 4bpp tile, 32-bit
    }
}

// 0x080619b4: map->animation from the header's +0x10.
void LoadTileAnimation(TileMap* map, const u8* header, const u8* pack) {
    const u8* def = pack + Word(header, 0x10);

    // 0x08061b7a
    TileAnimation* a = static_cast<TileAnimation*>(HeapAlloc(sizeof(TileAnimation)));
    map->animation = a;
    a->count = def[4];
    u32 n = map->layerCount, i = 0;
    do a->charBase[i] = map->layerData[i]->charOffset; while (++i, --n);

    if (!a->count) return;
    a->states = reinterpret_cast<TileAnimation::State*>(LoadCopy(pack + Word(def, 8)));  // 0x08061b9e
    a->sources = static_cast<TileAnimation::Source*>(HeapAlloc(a->count * 8));          // 0x08061bd4

    // 0x08061af0: the scripts.
    for (u32 k = 0; k < a->count; ++k) {
        const u8* s = pack + Word(def, 0xc + k * 4);
        void* d = DecompressToHeap(s);
        a->sources[k].script = d == kStored ? s + 4 : static_cast<const u8*>(d);
    }

    // 0x08061b16: the tile data (script +4), each compressed block
    // decompressed once and shared, through a table on the stack. Stored
    // tile data is used in place, size word included.
    struct Seen { const u8* src; const u8* copy; };
    Seen* seen = static_cast<Seen*>(__builtin_alloca(a->count * sizeof(Seen)));
    u8 seenCount = 0;
    for (u32 k = 0; k < a->count; ++k) {
        const u8* t = pack + Word(a->sources[k].script, 4);
        if (CompressionType(t) != 3) {
            Seen* e = seen;
            u32 m = seenCount;
            for (; m && e->src != t; --m) ++e;
            if (!m) {
                ++seenCount;
                e->src = t;
                e->copy = static_cast<const u8*>(DecompressToHeap(t));
            }
            t = e->copy;
        }
        a->sources[k].tiles = t;
    }

    // 0x08061a78: show every first frame.
    for (u32 k = 0; k < a->count; ++k) ShowFrame(a, a->states[k], a->sources[k]);
}

// 0x080619e0: frees what is in the heap (address >> 26 == 0, not ROM). Tile
// data shared by two entries is freed twice.
void FreeTileAnimation(TileAnimation* a) {
    if (u32 n = a->count * 2) {
        const u8** p = &a->sources[0].script;
        do {
            if ((reinterpret_cast<u32>(*p) >> 26) == 0) HeapFree(const_cast<u8*>(*p));
            ++p;
        } while (--n);
        HeapFree(a->states);
        HeapFree(a->sources);
    }
    HeapFree(a);
}

// ---------------------------------------------------------------- layers

// 0x08062096
void CreateLayers(TileMap* map, const u8* rec, u32 count) {
    MapLayer* l = static_cast<MapLayer*>(HeapAlloc(count * sizeof(MapLayer)));
    for (u32 i = 0; i != count; ++i, ++l, rec += 0x30) {
        map->layerData[i] = l;
        l->speedX = Half(rec, 8);
        l->speedY = Half(rec, 0xa);
        l->flagsX = rec[0x1e] & 1;
        l->flagsY = (rec[0x1e] >> 1) & 1;
        l->widthBlocks = rec[0x1c];
        l->heightBlocks = rec[0x1d];
        l->screenOffset = Half(rec, 6);
        l->charOffset = Half(rec, 4);
        l->control = Half(rec, 0);
        l->bg = rec[0x1f];
    }
}

// 0x0806222a: the tiles, straight into VRAM. With a tile list (+0x2c), only
// the listed tiles are written; the list sits inside a second wrapper.
void LoadLayerTiles(const u8* rec, const u8* pack) {
    const u8* src = pack + Word(rec, 0x20);
    void* dst = reinterpret_cast<void*>(0x06000000 | Half(rec, 4));
    if (!Word(rec, 0x2c)) {
        Decompress(src, dst);
        return;
    }
    const u8* list = pack + Word(rec, 0x2c);
    void* outer = DecompressToHeap(list);
    const u8* inner = outer == kStored ? list + 4 : static_cast<const u8*>(outer);
    u32 size = DecompressedSize(inner);
    if (!size) size = Word(inner, 0);
    void* d = DecompressToHeap(inner);
    const u16* indices = reinterpret_cast<const u16*>(d == kStored ? inner + 4 : d);
    void* runs = BuildTileRuns(indices, size, 32);
    if (d != kStored) HeapFree(d);
    if (outer != kStored) HeapFree(outer);
    DecompressRuns(src, dst, runs);
    HeapFree(runs);
}

// 0x080622e4: the 32-byte blocks (4x4 screen entries each).
void LoadBlocks(MapLayer* l, const u8* rec, const u8* pack) {
    const u8* src = pack + Word(rec, 0x28);
    u32 size = CompressionType(src) == 3 ? Word(src, 0) : DecompressedSize(src);
    l->blockCount = size >> 5;
    l->blocks = static_cast<u16*>(HeapAlloc(size));
    Decompress(src, l->blocks);
}

// 0x08062312: point the blocks' entries at this layer's tiles and palettes
// (the record's +0xc maps the 16 palette numbers).
void RemapBlocks(MapLayer* l, const u8* rec) {
    u32 base = (l->charOffset >> 5) & 0x3ff;
    const u8* palettes = rec + 0xc;
    u16* e = l->blocks;
    u32 n = l->blockCount;
    do {
        for (s32 k = 15; k >= 0; --k) e[k] = u16(((e[k] & 0xfff) | (palettes[e[k] >> 12] << 12)) + base);
        e += 16;
    } while (--n);
}

// 0x0806205a
void LoadLayers(TileMap* map, const u8* header, const u8* pack) {
    u32 n = header[0];
    map->layerCount = n;
    map->videoMode = header[1];
    const u8* rec = header + 0x1c;
    CreateLayers(map, rec, n);
    MapLayer* l = map->layerData[0];
    do {
        LoadLayerTiles(rec, pack);
        l->blockMap = reinterpret_cast<u16*>(LoadCopy(pack + Word(rec, 0x24)));  // 0x080622ae
        LoadBlocks(l, rec, pack);
        RemapBlocks(l, rec);
        ++l;
        rec += 0x30;
    } while (--n);
}

// 0x08061f58
void FreeLayers(TileMap* map) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        HeapFree(map->layerData[i]->blockMap);
        HeapFree(map->layerData[i]->blocks);
    }
    HeapFree(map->layerData[0]);
}

// ----------------------------------------------------------- scroll limits
// The divisions are SWI 6 (signed).

// The camera limit on one axis: the least (size - screen) / speed over the
// layers that do not wrap (0x0806215e x, 0x080621c4 y).
u32 CameraLimit(const TileMap* map, bool vertical) {
    u32 limit = ~0u;
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        const MapLayer* l = map->layerData[i];
        u8 flags = vertical ? l->flagsY : l->flagsX;
        u32 blocks = vertical ? l->heightBlocks : l->widthBlocks;
        u16 speed = vertical ? l->speedY : l->speedX;
        if (flags & 1) continue;
        u32 range = (blocks * 32 - (vertical ? 160 : 240)) << 8;
        if (!speed) continue;
        u32 v = s32(range) / s32(speed);
        if (v < limit) limit = v;
    }
    return limit;
}

// Each layer's own limit for that camera limit, taken modulo the layer's
// size when it goes past (0x08062190 x, 0x080621f6 y). A layer with speed 0
// gets the unscaled size in pixels.
void SetLayerLimits(TileMap* map, bool vertical, u32 camera) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        u32 screen = vertical ? 160 : 240;
        u32 range = (vertical ? l->heightBlocks : l->widthBlocks) * 32 - screen;
        u32 v = (vertical ? l->speedY : l->speedX) * camera;
        if (v == 0) v = range;
        else if ((range << 8) < v) v = s32(v) % s32((range << 8) + (screen << 8));
        if (vertical) {
            l->maxYFrac = u8(v);
            l->maxY = u16(v >> 8);
        } else {
            l->maxXFrac = u8(v);
            l->maxX = u16(v >> 8);
        }
    }
}

// 0x0806214a
void SetScrollLimits(TileMap* map) {
    SetLayerLimits(map, false, CameraLimit(map, false));
    SetLayerLimits(map, true, CameraLimit(map, true));
}

// 0x08062012 / 0x08061fca, from the pack instead of the loaded layers.
u32 LevelCameraLimit(u32 mode, u32 level, bool vertical) {
    const u8* header = LevelHeader(static_cast<const u8*>(GetResource(mode)), level);
    const u8* rec = header + 0x1c;
    u32 n = header[0];
    u32 limit = ~0u;
    do {
        --n;
        u16 speed = Half(rec, vertical ? 0xa : 8);
        u32 range = (rec[vertical ? 0x1d : 0x1c] * 32 - (vertical ? 160 : 240)) << 8;
        if (!(rec[0x1e] & 1) && speed) {
            u32 v = s32(range) / s32(speed);
            if (v < limit) limit = v;
        }
        rec += 0x30;
    } while (s32(n) > 0);
    return limit;
}

// 0x08061f9a: coord / a layer's speed (r7 picks the speed: 8 x, 10 y).
s32 ByLayerSpeed(u32 mode, u32 level, u32 coord, u32 layer, u32 speedOffset) {
    const u8* rec = LevelHeader(static_cast<const u8*>(GetResource(mode)), level) + 0x1c + layer * 0x30;
    u16 speed = Half(rec, speedOffset);
    if (!speed) return 0;
    return s32(coord << 8) / s32(speed);
}
}  // namespace

// ---------------------------------------------------------------------------

s16 LayerX(u32 mode, u32 level, u16 x, u8 layer) { return s16(ByLayerSpeed(mode, level, x, layer, 8)); }    // 0x08061f7e
s16 LayerY(u32 mode, u32 level, u16 y, u8 layer) { return s16(ByLayerSpeed(mode, level, y, layer, 0xa)); }  // 0x08061f8c

s16 TileMap::WidthOf(u32 mode, u32 level) { return s16(LevelCameraLimit(mode, level, false)); }  // 0x08062012
s16 TileMap::HeightOf(u32 mode, u32 level) { return s16(LevelCameraLimit(mode, level, true)); }  // 0x08061fca

void TileMap::Load(void* palettes, u32 mode, u32 level) {  // 0x08061ec8
    ResourceCount();  // result unused
    const u8* pack = static_cast<const u8*>(GetResource(mode));
    const u8* header = LevelHeader(pack, level);
    Decompress(pack + Word(header, 0x18), *reinterpret_cast<void**>(static_cast<u8*>(palettes) + 8));  // 0x08062086
    LoadAttributes(this, header, pack);
    LoadLayers(this, header, pack);
    SetScrollLimits(this);
    LoadTileAnimation(this, header, pack);
    LoadMapObjects(this, header, pack);
    Scrolled();
    gTileMapLoaded |= 1;
}

void TileMap::Unload() {  // 0x08061f30
    gTileMapLoaded = 0;
    FreeAttributes(this);
    FreeTileAnimation(animation);
    FreeMapObjects(objects);
    FreeLayers(this);
}

// 0x0806197e
u8 TileMap::Attribute(u32 x, u32 y) {
    const MapAttributes* a = attributes;
    if (!a) return 0;
    u8 block = a->blockMap[(y >> 5) * a->widthBlocks + (x >> 5)];
    return a->blockAttributes[block * 16 + ((y >> 3) & 3) * 4 + ((x >> 3) & 3)];
}

// 0x080620e2: each layer's scroll from the camera, unless it auto-scrolls.
void TileMap::UpdateLayerPositions() {
    for (s32 i = layerCount - 1; i >= 0; --i) {
        MapLayer* l = layerData[i];
        u32 v = u16(left) * l->speedX;
        if (!(l->flagsX & 4)) {
            if (l->flagsX & 1) {
                u32 r = (l->widthBlocks * 32 - 240) << 8;
                if (v > r) v = s32(v) % s32(r + 0xf000);
            }
            l->xFrac = u8(v);
            l->x = u16(v >> 8);
        }
        v = u16(top) * l->speedY;
        if (!(l->flagsY & 4)) {
            if (l->flagsY & 1) {
                u32 r = (l->heightBlocks * 32 - 160) << 8;
                if (v > r) v = s32(v) % s32(r + 0xa000);
            }
            l->yFrac = u8(v);
            l->y = u16(v >> 8);
        }
    }
}

// 0x08061a24: advance the running animations; a frame passes when the
// timer overflows. A sequence whose byte 1 is set holds its last frame.
void AnimateTiles(TileAnimation* a) {
    TileAnimation::State* st = a->states;
    TileAnimation::Source* src = a->sources;
    for (u32 n = a->count; n; --n, ++st, ++src) {
        if (!(st->flags & 1)) continue;
        u32 t = st->timer + st->speed;
        st->timer = u8(t);
        if (!(t & 0x100)) continue;
        const u8* seq = src->script + Half(src->script, 8 + st->sequence * 2);
        u32 f = st->frame + 1;
        if (s32(f - seq[0]) >= 0) f -= seq[1] ? 1 : seq[0];
        st->frame = u8(f);
        ShowFrame(a, *st, *src);
    }
}

// ------------------------------------------------------------------ scrolling

namespace {
// The flags and 24.8 position as one word (+0x18 / +0x1c).
inline u32& PosWord(u8* flags) { return *reinterpret_cast<u32*>(flags); }

// 0x08062366: the camera step becomes each camera-driven layer's speed.
void SetLayerSteps(TileMap* map) {
    u32 sign = map->stepSign;
    u32 dx = map->stepXFrac | map->stepX << 8;
    u32 dy = map->stepYFrac | map->stepY << 8;
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        if (!(l->flagsX & 4)) {
            l->flagsX = u8((l->flagsX & ~2) | (sign & 1) << 1);
            l->autoSpeedX = u16((l->speedX * dx) >> 8);
        }
        if (!(l->flagsY & 4)) {
            l->flagsY = u8((l->flagsY & ~2) | ((sign >> 1) & 1) << 1);
            l->autoSpeedY = u16((l->speedY * dy) >> 8);
        }
    }
}

// 0x080623b8: move every layer by its speed, remembering where it was.
void MoveLayers(TileMap* map) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        u32 w = PosWord(&l->flagsX);
        s32 d = (w & 2) ? -s32(l->autoSpeedX) : l->autoSpeedX;
        u32 pos = w >> 8;
        l->prevX = u16(pos >> 8);
        pos += d;
        l->xFrac = u8(pos);
        l->x = u16(pos >> 8);

        w = PosWord(&l->flagsY);
        d = (w & 2) ? -s32(l->autoSpeedY) : l->autoSpeedY;
        pos = w >> 8;
        l->prevY = u16(pos >> 8);
        pos += d;
        l->yFrac = u8(pos);
        l->y = u16(pos >> 8);
    }
}

// 0x08062454 / 0x08062472 (x), 0x080624ea / 0x08062508 (y): put every
// camera-driven layer at 0 or at its limit.
void LayersToStart(TileMap* map, bool vertical) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        if (vertical ? (l->flagsY & 4) : (l->flagsX & 4)) continue;
        if (vertical) { l->yFrac = 0; l->y = 0; }
        else { l->xFrac = 0; l->x = 0; }
    }
}
void LayersToLimit(TileMap* map, bool vertical) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        if (vertical ? (l->flagsY & 4) : (l->flagsX & 4)) continue;
        if (vertical) { l->yFrac = l->maxYFrac; l->prevY = l->y = l->maxY; }
        else { l->xFrac = l->maxXFrac; l->prevX = l->x = l->maxX; }
    }
}

// 0x080623fe (x) / 0x08062494 (y): wrap the layers that wrap, at the
// start when moving back and at the end when moving on. When a layer
// that does not wrap leaves the map, every camera-driven layer is put back at
// the start or the limit and the check ends there.
void KeepInRange(TileMap* map, bool vertical) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        u8* flags = vertical ? &l->flagsY : &l->flagsX;
        u16& pos = vertical ? l->y : l->x;
        u32 blocks = vertical ? l->heightBlocks : l->widthBlocks;
        u32 screen = vertical ? 160 : 240;
        u32 w = PosWord(flags);
        if (w & 2) {  // moving back: check the start
            s32 p = s32(w) >> 8;
            if (p >= 0) continue;
            if (!(w & 1)) {
                LayersToStart(map, vertical);
                return;
            }
            pos = u16((p + (blocks << 13)) >> 8);
        } else {      // moving on: check the limit
            u32 range = blocks * 32 - screen;
            u32 px = w >> 16;
            if (range > px) continue;
            if (!(w & 1)) {
                LayersToLimit(map, vertical);
                return;
            }
            range += screen;
            if (range > px) continue;
            pos = u16(px - range);
        }
    }
}

// 0x0806252a: draw the tile column / row that came into view when a layer
// crossed an 8-pixel boundary (32x32-tile screens only).
void DrawEdges(TileMap* map) {
    for (s32 i = map->layerCount - 1; i >= 0; --i) {
        MapLayer* l = map->layerData[i];
        bool small = !(l->control & 0xc000);
        if ((l->prevX ^ l->x) & 8) {
            u32 x = l->x;
            if (!(l->flagsX & 2)) x += 240;
            if (small) DrawLayerColumn(l, x);
        }
        if ((l->prevY ^ l->y) & 8) {
            u32 y = l->y;
            if (!(l->flagsY & 2)) y += 160;
            if (small) DrawLayerRow(l, y);
        }
    }
}
}  // namespace

void TileMap::Draw() {  // 0x08062348
    SetLayerSteps(this);
    MoveLayers(this);
    KeepInRange(this, false);
    KeepInRange(this, true);
    DrawEdges(this);
}

// 0x080625cc: draw the whole visible width of a layer.
void RefreshLayerState(const void* state) {
    MapLayer* l = static_cast<MapLayer*>(const_cast<void*>(state));
    u32 x = l->x;
    if (!(l->control & 0xc000)) {
        for (u32 n = 31; n; --n, x += 8) DrawLayerColumn(l, x);
    } else {
        for (u32 n = 64; n; --n, x += 8) DrawLargeLayerColumn(l, x);
    }
}

// 0x0806257e: place the layers for the camera, set their control registers,
// draw them and turn them on in the video mode the level asks for.
void TileMap::Scrolled() {
    UpdateLayerPositions();
    u32 enable = 0;
    MapLayer* l = layerData[0];
    for (u32 n = layerCount; n; --n, ++l) {
        (&REG_BG0CNT)[l->bg] = l->control;
        enable |= 1 << (l->bg + 8);
        RefreshLayerState(l);
    }
    REG_DISPCNT = u16((REG_DISPCNT & ~0xf07) | enable | videoMode);
}

void TileMap::ApplyScroll() {  // 0x080625fe
    if (!(gTileMapLoaded & 1)) return;
    vu16* reg = &REG_BG0HOFS;
    const MapLayer* l = layerData[0];
    for (u32 n = layerCount; n; --n, ++l, reg += 2) {
        reg[0] = u8(l->x);  // the low byte only
        reg[1] = u8(l->y);
    }
}

void SetTileAnimationSequence(TileAnimation* a, u32 index, u32 sequence) {  // 0x08061a14
    TileAnimation::State& st = a->states[index];
    st.sequence = u8(sequence);
    st.frame = 0;
    st.timer = 0;
}

}  // namespace game
