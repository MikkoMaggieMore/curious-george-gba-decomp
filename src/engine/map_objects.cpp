// Map objects (0x08062e58..0x0806318c): animated groups of blocks a level
// places on its layers (doors, switches...). Each plays a script whose
// frames rewrite blocks of a layer's block map, and optionally the collision
// map, and redraw them. LevelMap reads the same table as its placed objects.
//
// The table (TileMap +0x28): u8 count at +0, the states (8 bytes each) at
// *(+4), one script pointer per object from +8. In the pack, the level
// header's +0x14 points at the same layout from +4, with offsets.
#include "game/display.hpp"

namespace game {

void  DrawMapBlock(MapLayer* l, u32 entry, u32 bx, u32 by);  // 0x08062630

namespace {
void* const kStored = reinterpret_cast<void*>(3);

struct ObjectState {   // 8 bytes
    u8 frame;          // +0
    u8 sequence;       // +1
    u8 speed;          // +2 from the sequence's byte 2
    u8 timer;          // +3
    u8 flags;          // +4 bit 1 writes collision, bit 2 writes blocks, bit 3 changed,
                       //    bit 6 mirrored horizontally, bit 7 vertically
    u8 layer;          // +5
    u8 bx;             // +6 block position on the layer
    u8 by;             // +7
};

// A script: +2 u8 width, +3 u8 height (in tiles), from +4 u16 offsets (from
// the script) of the sequences. A sequence: u8 frame count, +2 u8 speed, from
// +4 u16 offsets (from the script) of the frames. A frame: u8 count, from +2
// 6-byte records {u8 bx, u8 by, u16 entry, u8 attribute, u8 pad}.
struct MapObjects {
    u8 count;
    u8 pad[3];
    ObjectState* states;   // +4
    const u8* scripts[1];  // +8
};

inline u16 Half(const u8* p, u32 off) { return *reinterpret_cast<const u16*>(p + off); }
inline const u8* Sequence(const u8* script, u32 s) { return script + Half(script, 4 + s * 2); }

MapObjects* Objects(const TileMap* map) { return reinterpret_cast<MapObjects*>(const_cast<u8*>(map->objects)); }

inline void Dma32(void* dst, const void* src, u32 words) {
    REG_DMA3SAD = reinterpret_cast<u32>(src);
    REG_DMA3DAD = reinterpret_cast<u32>(dst);
    REG_DMA3CNT = 0x84000000 | words;
}

// 0x0806305e: write the current frame of one object.
void ShowObjectFrame(TileMap* map, const ObjectState& st, const u8* script) {
    if (st.sequence >= script[0]) return;
    const u8* seq = Sequence(script, st.sequence);
    if (st.frame >= seq[0]) return;
    const u8* frame = script + Half(seq, 4 + st.frame * 2);
    MapLayer* layer = map->layerData[st.layer];
    MapAttributes* attributes = map->attributes;
    const u8* rec = frame + 2;
    s32 n = frame[0];
    do {
        u32 y = rec[1];
        if (st.flags & 0x80) y = (script[3] >> 2) - 1 - y;
        y += st.by;
        u32 x = rec[0];
        if (st.flags & 0x40) x = (script[2] >> 2) - 1 - x;
        x += st.bx;
        u32 index = layer->widthBlocks * y + x;
        if (st.flags & 2) attributes->blockMap[index] = rec[4];
        if (st.flags & 4) {
            u16 entry = u16(Half(rec, 2) ^ ((st.flags & 0xc0) << 8));
            layer->blockMap[index] = entry;
            if (!(layer->control & 0xc000)) DrawMapBlock(layer, entry, x, y);
            // affine layers: 0x08062afc, a lone return
        }
        rec += 6;
    } while (--n > 0);
}
}  // namespace

// 0x08062e58
void LoadMapObjects(TileMap* map, const u8* header, const u8* pack) {
    const u8* def = pack + *reinterpret_cast<const u32*>(header + 0x14);
    u32 count = def[4];
    if (!count) {
        map->objects = nullptr;
        return;
    }
    u32 size = count * 4 + 8;
    MapObjects* t = static_cast<MapObjects*>(HeapAlloc(size));
    map->objects = reinterpret_cast<u8*>(t);

    // 0x08062eba: copy the definition, then turn the script offsets into
    // pointers, sharing repeated ones. The compression tests are given the
    // offset itself, not the address, so they read the BIOS area.
    Dma32(t, def + 4, size >> 2);
    const u32* offsets = reinterpret_cast<const u32*>(def + 0xc);
    for (u32 i = 0; i < t->count; ++i) {
        u32 off = offsets[i];
        if (CompressionType(reinterpret_cast<const void*>(off)) == 3) {
            t->scripts[i] = pack + off;
            continue;
        }
        u32 j = i;
        while (j && offsets[j - 1] != off) --j;
        if (j) t->scripts[i] = t->scripts[j - 1];
        else t->scripts[i] = static_cast<const u8*>(DecompressToHeap(reinterpret_cast<const void*>(off)));
    }

    // 0x08062f1c: the states, decompressed or copied.
    const u8* src = pack + reinterpret_cast<u32>(t->states);
    void* d = DecompressToHeap(src);
    if (d == kStored) {
        u32 bytes = *reinterpret_cast<const u32*>(src);
        d = HeapAlloc(bytes);
        Dma32(d, src + 4, bytes >> 2);
    }
    t->states = static_cast<ObjectState*>(d);

    // 0x08063046: show every first frame.
    for (u32 i = 0; i < t->count; ++i) ShowObjectFrame(map, t->states[i], t->scripts[i]);
}

// 0x08062e86: scripts above 0x08000000 are in ROM and stay.
void FreeMapObjects(const u8* objects) {
    if (!objects) return;
    MapObjects* t = reinterpret_cast<MapObjects*>(const_cast<u8*>(objects));
    HeapFree(t->states);
    for (u32 i = 0; i < t->count; ++i)
        if (s32(t->scripts[i]) <= 0x08000000) HeapFree(const_cast<u8*>(t->scripts[i]));
    HeapFree(t);
}

// 0x08063120, each frame from VBlank (before TileMap::ApplyScroll): advance
// the running objects like the tile animations (a sequence whose byte 1 is
// set holds its last frame) and redraw the ones that changed.
void AnimateMapObjects(TileMap* map) {
    MapObjects* t = Objects(map);
    if (!t) return;
    ObjectState* st = t->states;
    const u8* const* script = t->scripts;
    for (u32 n = t->count; n; --n, ++st, ++script) {
        if (!(st->flags & 1)) continue;
        u32 timer = st->timer + st->speed;
        st->timer = u8(timer);
        if (timer & 0x100) {
            const u8* seq = Sequence(*script, st->sequence);
            u32 f = st->frame + 1;
            if (s32(f - seq[0]) >= 0) f -= seq[1] ? 1 : seq[0];
            st->frame = u8(f);
        } else if (!(st->flags & 8)) {
            continue;
        }
        ShowObjectFrame(map, *st, *script);
        st->flags &= ~8;
    }
}

// ---------------------------------------------------------------------------
// Accessors, none of them called (0x08062f54..0x08063046).

u32 MapObjectSequence(const TileMap* map, u32 i) { return Objects(map)->states[i].sequence; }  // 0x08062f54

// 0x08062f5e: start another sequence from its first frame.
void SetMapObjectSequence(TileMap* map, u32 i, u32 sequence) {
    MapObjects* t = Objects(map);
    ObjectState& st = t->states[i];
    if (st.sequence == sequence) return;
    const u8* script = t->scripts[i];
    if (s32(sequence - script[0]) >= 0) return;
    st.sequence = u8(sequence);
    st.frame = 0;
    st.timer = 0;
    st.speed = Sequence(script, sequence)[2];
    st.flags |= 8;
}

u32 MapObjectFrame(const TileMap* map, u32 i) { return Objects(map)->states[i].frame; }  // 0x08062f9a

// 0x08062fa4: after checking against the state, the original stores to
// address i * 4 instead of to the state, so the call does nothing useful.
void SetMapObjectFrame(TileMap* map, u32 i, u32 frame) {
    MapObjects* t = Objects(map);
    const ObjectState& st = t->states[i];
    if (st.frame == frame) return;
    const u8* script = t->scripts[i];
    if (s32(st.sequence - script[0]) >= 0) return;
    if (s32(frame - Sequence(script, st.sequence)[0]) >= 0) return;
    volatile u8* wrong = reinterpret_cast<volatile u8*>(i * 4);
    wrong[0] = u8(frame);
    wrong[4] |= 8;
    wrong[3] = 0;
}

u32 MapObjectSpeed(const TileMap* map, u32 i) { return Objects(map)->states[i].speed; }               // 0x08062fe2
void SetMapObjectSpeed(TileMap* map, u32 i, u32 v) { Objects(map)->states[i].speed = u8(v); }         // 0x08062fec
u32 MapObjectFlags(const TileMap* map, u32 i) { return Objects(map)->states[i].flags; }               // 0x08062ff6
void SetMapObjectFlags(TileMap* map, u32 i, u32 bits) { Objects(map)->states[i].flags |= u8(bits); }  // 0x08063000
void ClearMapObjectFlags(TileMap* map, u32 i, u32 bits) { Objects(map)->states[i].flags &= u8(~bits); }  // 0x0806300e

// 0x0806301e: whether object i is on its sequence's last frame; the
// sequence is looked up in the first object's script whatever i is.
bool MapObjectOnLastFrame(const TileMap* map, u32 i) {
    const MapObjects* t = Objects(map);
    const ObjectState& st = t->states[i];
    return st.frame == Sequence(t->scripts[0], st.sequence)[0] - 1;
}

}  // namespace game
