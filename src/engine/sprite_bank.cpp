// The sprite bank (0x08063b28..0x08064c00): the sprite engine under Sprite.
// It keeps up to `count` entries (SpriteOam, 0x48 bytes), animates and moves
// them once per Draw, gives their frames VRAM tiles from a block allocator,
// keeps the sixteen hardware palettes as a most-recently-used list, and
// builds an OAM shadow that the VBlank handler copies to OAM with the tiles.
//
// The ROM's helpers pass the bank in r4 and the entry in r5, and four of
// them are ARM routines the constructor copies into IWRAM by DMA (installed by
// 0x08063c30, 0x08064848, 0x080645b4 and 0x0806403e). Here they are members.
#include "game/display.hpp"
#include "game/sprite.hpp"
#include "gba/hardware.hpp"

namespace game {

void  CopyBlocks32(const void* src, void* dst, u32 blocks);  // 0x08066cd8

u8 gSpriteEngineFlags;  // 0x03001354

namespace {
constexpr u32 kPackMagic = 0x10004;
constexpr u32 kEntrySize = 0x48;

// SpriteOam::flags and ::control bits the bank reads (see Sprite).
constexpr u8 kFlipped = 1u << 0;
constexpr u8 kSpeedXNegative = 1u << 1;
constexpr u8 kSpeedYNegative = 1u << 2;
constexpr u8 kFinished = 1u << 3;
constexpr u8 kHidden = 1u << 4;
constexpr u8 kScreenFixed = 1u << 5;
constexpr u8 kSemiTransparent = 1u << 6;
constexpr u8 kFree = 1u << 7;           // released by the next Draw

constexpr u8 kHeld = 1u << 1;
constexpr u8 kScaledTimer = 1u << 2;    // the speed was set by Sprite::SetSpeed: keep it
constexpr u8 kReverse = 1u << 3;        // Sprite::kStopped: the animation runs backwards
constexpr u8 kNeedsTiles = 1u << 4;
constexpr u8 kOutOfVram = 1u << 5;
constexpr u8 kStepPerDraw = 1u << 6;    // Sprite::kControl40: one step per Draw, not per VBlank

constexpr u8 kEngineRunning = 1u << 0;
constexpr u8 kOamPending = 1u << 1;

// Size class (log2 of the tile count) of each OAM shape and size: square
// 1, 4, 16, 64 tiles; wide and tall 2, 4, 8, 32 (0x08064718).
const u8 kTileClass[12] = {0, 2, 4, 6, 1, 2, 3, 5, 1, 2, 3, 5};

// The upper two bits of each pixel of a packed tile, by its byte (IWRAM).
// IWRAM 0x03002150 in the original, copied there from ROM 0x083e2b44.
const u32* PackedTileHighBits() { return reinterpret_cast<const u32*>(0x083e2b44); }

u16 U16At(const u8* p, u32 offset) { return *reinterpret_cast<const u16*>(p + offset); }
u32 U32At(const u8* p, u32 offset) { return *reinterpret_cast<const u32*>(p + offset); }

void HideAllOam() {  // 0x08063c14
    for (u32 a = gba::OAM; a != gba::OAM + 0x400; a += 8) *reinterpret_cast<vu16*>(a) = 0x200;
}

// 0x08064168 (ARM, called in place from IWRAM as 0x03001a68): an empty block.
void ResetBlock(SpriteTileAllocator* t, u32 block) {
    t->used[block] = 0;
    for (u32 i = 0; i < 64; ++i) t->freeSlots[block][i] = u8(i * 2);  // table 0x0806419c, by DMA
}
}  // namespace

bool SpriteOamPending() { return gSpriteEngineFlags & kOamPending; }  // 0x08063bec

// ---------------------------------------------------------------------------
// Construction

SpriteBank::SpriteBank(u16 resource, u8 mode, u16 count) {  // 0x0805ea54
    Init(resource, &gTasks->flags, mode, count);
}

SpriteBank::~SpriteBank() {  // 0x0805ea84
    Destroy();
    if (gSpriteManager->bank == this) gSpriteManager->bank = nullptr;
}

void SpriteBank::Init(u16 resource, u8* tasks, u8 mode, u16 count) {  // 0x08063b28
    LoadPack(resource);
    CreateEntries(count);
    CreateOam();
    CreateTileAllocator(mode);
    CreateUploadQueue();
    order = static_cast<u8*>(HeapAlloc(0x100));  // 0x08063dfc
    CreatePaletteSlots(tasks);
    HideAllOam();
    // The IWRAM routines are copied in here (0x08063c30, 0x08064848,
    // 0x080645b4, 0x0806403e).
    REG_DISPCNT |= 0x1040;  // sprites on, one-dimensional tile mapping
    lastDrawVblanks = vblanks;
    gSpriteEngineFlags = kEngineRunning;  // a halfword store in the ROM
}

void SpriteBank::Destroy() {  // 0x08063ba0
    gSpriteEngineFlags = 0;
    HideAllOam();
    FreeResources();
    HeapFree(paletteSlots);
    HeapFree(uploadSources);
    HeapFree(uploadKinds);
    HeapFree(uploads);
    HeapFree(freeList);  // the entries' block
    HeapFree(oam);
    HeapFree(order);
    HeapFree(tiles);
}

// Each resource of the pack, decompressed into the heap unless stored.
void SpriteBank::LoadPack(u16 resource) {  // 0x08063d28
    ResourceCount();
    pack = static_cast<const SpritePack*>(GetResource(resource));
    while (pack->magic != kPackMagic) {}  // not a sprite pack: hang
    const u8* base = reinterpret_cast<const u8*>(pack);
    u32 n = pack->count;
    resources = static_cast<const u8**>(HeapAlloc(n * 4));
    for (u32 i = 0; i < n; ++i) {
        const u8* src = base + pack->offsets[i];
        resources[i] = src;
        void* d = DecompressToHeap(src);
        if (d != reinterpret_cast<void*>(3)) resources[i] = static_cast<const u8*>(d);
    }
}

// Frees the decompressed resources (those not in ROM). With a single
// resource the loop never runs and it is leaked.
void SpriteBank::FreeResources() {  // 0x08063c50
    s32 last = s32(pack->count) - 1;
    if (last != 0) {
        for (s32 i = last; i >= 0; --i) {
            const u8* r = resources[i];
            if ((reinterpret_cast<u32>(r) >> 26) == 0) HeapFree(const_cast<u8*>(r));
        }
    }
    HeapFree(resources);
}

// One block: the free list, the used list, then the entries.
void SpriteBank::CreateEntries(u16 count) {  // 0x08063d70
    u32 listBytes = count * 2 + 2;
    u8* block = static_cast<u8*>(HeapAlloc(count * kEntrySize + listBytes * 2));
    freeList = reinterpret_cast<u16*>(block);
    usedList = reinterpret_cast<u16*>(block + listBytes);
    entries = reinterpret_cast<SpriteOam*>(block + listBytes * 2);
    freeList[0] = u16(count * 2);
    u16* p = freeList + 1;
    for (s32 off = (count - 1) * kEntrySize; off >= 0; off -= kEntrySize) *p++ = u16(off);
    MemFill(usedList, 0, listBytes & ~3u);  // DMA, whole words
}

void SpriteBank::CreateOam() {  // 0x08063dcc
    oam = static_cast<SpriteOamShadow*>(HeapAlloc(sizeof(SpriteOamShadow)));
    oam->next = oam->entries;
    MemFill(oam->entries, 0, 0x400);
}

// Sixteen free blocks, or eight in the bitmap modes (3 and up), where the
// lower half of sprite VRAM belongs to the background.
void SpriteBank::CreateTileAllocator(u8 mode) {  // 0x08063ce0
    SpriteTileAllocator* t = static_cast<SpriteTileAllocator*>(HeapAlloc(sizeof(SpriteTileAllocator)));  // 0x0806451a
    tiles = t;
    tileLinks = t->links;
    for (u32 i = 0; i <= 16; ++i) t->freeBlocks[i] = u8(16 - i);  // 0x08064534
    if (mode >= 3) t->freeBlocks[0] = 8;
    MemFill(t->classLists, 0, 0x220);                    // 0x0806454e
    for (u32 b = 0; b < 16; ++b) ResetBlock(t, b);       // 0x08064570
    MemFill(t->links, 0xff, 0x400);                      // 0x0806458c: the first 512 only
}

void SpriteBank::CreateUploadQueue() {  // 0x08063cfa
    uploadSources = static_cast<const u8**>(HeapAlloc(0x1000));
    uploadKinds = static_cast<u8*>(HeapAlloc(0x400));
    uploads = static_cast<SpriteUploads*>(HeapAlloc(sizeof(SpriteUploads)));
    uploads->count = 0;
}

void SpriteBank::CreatePaletteSlots(u8* tasks) {  // 0x08063c74
    taskFlags = tasks;
    const u8* base = reinterpret_cast<const u8*>(pack);
    u32 palettes = (U16At(base, pack->palettesOffset) + 1) & ~1u;
    SpritePaletteSlots* s = static_cast<SpritePaletteSlots*>(HeapAlloc(palettes + 0x42));
    paletteSlots = s;
    s->head = 0;
    for (u32 i = 0; i < 15; ++i) s->next[i] = u8(i + 1);
    s->next[15] = 0xff;
    s->tail = 15;
    for (u32 i = 15; i > 0; --i) s->prev[i] = u8(i - 1);
    s->prev[0] = 0xff;
    MemFill(s->slotPalette, 0xff, 32 + palettes);  // slots and palettes all unused
}

// Forgets which palettes are loaded (the slot order stays).
void SpriteBank::Clear() {  // 0x08063bfc
    const u8* base = reinterpret_cast<const u8*>(pack);
    s32 n = U16At(base, pack->palettesOffset) + 31;
    u8* p = reinterpret_cast<u8*>(paletteSlots->slotPalette);
    for (; n >= 0; --n) p[n] = 0xff;
}

// ---------------------------------------------------------------------------
// Entries

SpriteOam* SpriteBank::Allocate(u16 resource) {  // 0x08063e2c
    u16 top = freeList[0];
    if (top == 0) return nullptr;
    u16 offset = freeList[top / 2];
    freeList[0] = u16(top - 2);
    SpriteOam* e = EntryAt(offset);
    MemFill(e, 0, kEntrySize);  // DMA
    u16 n = u16(usedList[0] + 1);
    usedList[0] = n;
    e->usedIndex = u8(n);
    usedList[n] = offset;
    e->resource = resource;
    UsePalette(e, resource);
    e->lastChunk = 0xffff;
    e->lastDrawn = 0xffff;
    return e;
}

// Back to the free list; the last used entry takes its place in the used list.
void SpriteBank::Free(SpriteOam* e) {  // 0x08063eca
    FreeTiles(e);
    u16 offset = u16(reinterpret_cast<u8*>(e) - reinterpret_cast<u8*>(entries));
    freeList[0] = u16(freeList[0] + 2);
    freeList[freeList[0] / 2] = offset;
    u16 n = usedList[0];
    usedList[0] = u16(n - 1);
    u16 moved = usedList[n];
    usedList[e->usedIndex] = moved;
    EntryAt(moved)->usedIndex = e->usedIndex;
}

IWRAM_ARM bool SpriteBank::ReleaseIfFlagged(SpriteOam* e) {  // 0x08063f90
    if (!(e->flags & kFree)) return false;
    Free(e);
    return true;
}

void SpriteBank::ForEachOam(void (*fn)(SpriteOam*)) {  // 0x08063fa6
    for (u32 i = usedList[0]; i != 0; --i) fn(EntryAt(usedList[i]));
}

// The resource's sixteen palette ids.
void SpriteBank::UsePalette(SpriteOam* e, u16 resource) {  // 0x08063e8c
    const u8* r = resources[resource];
    const u16* ids = reinterpret_cast<const u16*>(r + U16At(r, 2));
    for (u32 i = 0; i < 16; ++i) e->palettes[i] = ids[i];
}

u16 SpriteBank::PaletteIndex(u16 resource, u32 index) {  // 0x08063eba
    const u8* r = resources[resource];
    return reinterpret_cast<const u16*>(r + U16At(r, 2))[index];
}

// The colours of one of the entry's palettes. Unlike BuildOam this does not
// skip the four-byte header of the palette block.
const u16* SpriteBank::PaletteColours(const SpriteOam* e, u32 index) {  // 0x08064410
    const u8* base = reinterpret_cast<const u8*>(pack);
    return reinterpret_cast<const u16*>(base + pack->palettesOffset + e->palettes[index] * 32);
}

// ---------------------------------------------------------------------------
// Frames

// Resource: +0 animation count, +2 offset of the palette ids, +4 offset of
// the tiles (0: each frame names shared tiles), +8 u32 offset of each
// animation. Animation: +0 frame count, +1 bit 0 holds the last frame, +2
// timer speed, +4 six bytes per frame (a u32 offset as two halves).
IWRAM_ARM bool SpriteBank::FrameOf(const SpriteOam* e, FrameRef* ref) {  // 0x08064372
    const u8* r = resources[e->resource];
    ref->resource = r;
    if (e->animation >= r[0]) return false;
    const u8* a = r + U32At(r, 8 + e->animation * 4);
    ref->animation = a;
    if (e->frame >= a[0]) return false;
    const u8* f = a + 4 + e->frame * 6;
    ref->frame = reinterpret_cast<const SpriteFrame*>(a + (U16At(f, 0) | U16At(f, 2) << 16));
    return true;
}

// The ROM returns whatever the registers held when the frame is missing.
const SpriteFrame* SpriteBank::Frame(const SpriteOam* e) {  // 0x08064360
    FrameRef ref{};
    FrameOf(e, &ref);
    return ref.frame;
}

u8 SpriteBank::FrameCount(const SpriteOam* e) {  // 0x080643c4
    FrameRef ref{};
    FrameOf(e, &ref);
    return ref.animation[0];
}

u16 SpriteBank::FrameWidth(const SpriteOam* e) { return u16(Frame(e)->widthTiles * 8); }    // 0x080643d6
u16 SpriteBank::FrameHeight(const SpriteOam* e) { return u16(Frame(e)->heightTiles * 8); }  // 0x080643ea

u8 SpriteBank::FrameDelay(const SpriteOam* e) {  // 0x080643fe
    FrameRef ref{};
    FrameOf(e, &ref);
    return ref.animation[2];
}

// ---------------------------------------------------------------------------
// Drawing

void SpriteBank::ClearOrder() { MemFill(order, 0xff, 0x100); }  // 0x08063e0c

// Buckets by background priority, then by priority (capped at 32). A key of
// 128 (priority 3 and 32) lands on the next-link table and is never drawn,
// and with 128 entries the last link is written past the table.
IWRAM_ARM void SpriteBank::SortByPriority() {  // 0x08063fce
    ClearOrder();
    for (u32 i = usedList[0]; i != 0; --i) {
        const SpriteOam* e = EntryAt(usedList[i]);
        u32 p = e->priority > 32 ? 32 : e->priority;
        u32 key = (e->layer & 3) * 32 + p;
        u8 old = order[key];
        order[key] = u8(i);
        order[0x80 + i] = old;
    }
}

// Once per game frame: release, update tiles, animate and move every entry
// in priority order, building the OAM shadow. Skipped while the last one
// has not reached OAM yet.
IWRAM_ARM void SpriteBank::Draw(TileMap* map) {  // 0x08063f0c
    if (gSpriteEngineFlags & kOamPending) return;
    oam->next = oam->entries;
    SortByPriority();
    uploads->count = 0;
    for (u32 key = 0; key < 0x80; ++key) {
        for (u8 i = order[key]; i != 0xff; i = order[0x80 + i]) {
            SpriteOam* e = EntryAt(usedList[i]);
            if (ReleaseIfFlagged(e)) continue;
            UpdateTiles(e, map);
            Animate(e);
            Move(e);
        }
    }
    HideRest();
    lastDrawVblanks = vblanks;
    *taskFlags &= ~2;
    gSpriteEngineFlags |= kOamPending;
}

// The rest of the shadow is hidden.
IWRAM_ARM void SpriteBank::HideRest() {  // 0x08064422
    for (SpriteOamShadow::Entry* p = oam->next; p != oam->entries + 128; ++p) p->attr0 = 0x200;
}

// Hidden entries give their tiles back. Otherwise the tiles are (re)loaded
// when the frame changed, then the frame is added to the OAM shadow.
IWRAM_ARM void SpriteBank::UpdateTiles(SpriteOam* e, const TileMap* map) {  // 0x0806426a
    e->control &= ~kOutOfVram;
    if (e->flags & kHidden) {
        e->control |= kNeedsTiles;
        FreeTiles(e);
        return;
    }
    FrameRef ref{};
    bool found;
    u16 shown = u16(e->animation | e->frame << 8);
    if ((e->control & kNeedsTiles) || shown != e->lastDrawn) {
        found = Reload(e, &ref);
        if (e->control & kOutOfVram) return;
    } else {
        found = FrameOf(e, &ref);
    }
    if (found && ref.frame->pieceCount != 0) {
        BuildOam(e, map, ref.frame);
        e->lastDrawn = u16(e->animation | e->frame << 8);
    }
}

// New tiles for the current frame, queued for upload.
IWRAM_ARM bool SpriteBank::Reload(SpriteOam* e, FrameRef* ref) {  // 0x080642e8
    FreeTiles(e);
    bool found = FrameOf(e, ref);
    if (!found) return false;
    e->control &= ~kNeedsTiles;
    if (!(e->control & kScaledTimer)) e->animSpeed = ref->animation[2];
    const u8* r = ref->resource;
    const u8* data = r + U16At(r, 4);
    if (data == r) {
        const u8* table = reinterpret_cast<const u8*>(pack) + pack->sharedTilesOffset;
        data = table + U32At(table, ref->frame->sharedTiles);
    }
    const u8* f = reinterpret_cast<const u8*>(ref->frame);
    u32 pieces = ref->frame->pieceCount;
    if (pieces != 0) {
        const u8* piece = f + f[5];
        do piece = AllocTiles(e, piece, data); while (--pieces != 0);
    }
    return found;
}

// Steps the frame timer by the elapsed VBlanks (or once), then the frame.
IWRAM_ARM void SpriteBank::Animate(SpriteOam* e) {  // 0x080641dc
    e->flags &= ~kFinished;
    if (e->control & kHeld) return;
    u32 step = e->animSpeed;
    if (!(e->control & kStepPerDraw)) {
        u32 now = vblanks;
        if (now < lastDrawVblanks) now += 0x100;
        step = e->animSpeed * (now - lastDrawVblanks);
    }
    u32 t = e->frameTimer + step;
    e->frameTimer = u8(t);
    u32 frames = t >> 8;
    if (frames == 0) return;
    FrameRef ref{};
    if (!FrameOf(e, &ref)) return;
    const u8* a = ref.animation;
    u32 count = a[0];
    s32 frame;
    if (e->control & kReverse) {
        frame = s32(e->frame) - s32(frames);
        if (frame < 0) {
            e->flags |= kFinished;
            if (a[1] & 1) {
                frame = 0;
            } else {
                e->lastDrawn |= 0xff00;
                do frame += count; while (frame < 0);
            }
        }
    } else {
        u32 f = e->frame + frames;
        if (f >= count) {
            e->flags |= kFinished;
            if (a[1] & 1) f = count - 1;
            else do f -= count; while (f >= count);
        }
        frame = s32(f);
    }
    e->frame = u8(frame);
}

// Position (16.8 fixed point) plus the signed speed.
IWRAM_ARM void SpriteBank::Move(SpriteOam* e) {  // 0x0806400c
    s32 vx = e->speedXFraction | e->speedX << 8;
    if (e->flags & kSpeedXNegative) vx = -vx;
    u32 x = (e->xFraction | u16(e->x) << 8) + vx;
    e->xFraction = u8(x);
    e->x = s16(x >> 8);
    s32 vy = e->speedYFraction | e->speedY << 8;
    if (e->flags & kSpeedYNegative) vy = -vy;
    u32 y = (e->yFraction | u16(e->y) << 8) + vy;
    e->yFraction = u8(y);
    e->y = s16(y >> 8);
}

// VBlank: the queued tiles, then the OAM shadow to OAM, unless the task list
// is busy with the sprite palette.
void SpriteBank::VBlank() {  // 0x08064440
    ++vblanks;
    if (!(gSpriteEngineFlags & kOamPending)) return;
    if (*taskFlags & 2) return;
    UploadTiles();
    CopyBlocks32(oam->entries, reinterpret_cast<void*>(gba::OAM), 32);
    gSpriteEngineFlags &= ~kOamPending;
}

// 0x08064490 (unused): copy `count` blocks of 512 bytes.
void Copy512Blocks(const u32* src, u32* dst, u32 count) {
    do {
        for (u32 i = 0; i < 128; ++i) *dst++ = *src++;
    } while (--count != 0);
}

// ---------------------------------------------------------------------------
// The IWRAM routines

// Every chunk of the entry back to its block. A block that was full goes
// back on its class list; one that is empty again goes back to the free
// blocks and off its class list.
IWRAM_ARM void SpriteBank::FreeTiles(SpriteOam* e) {  // 0x03001960 (ROM 0x08064060)
    if (e->lastChunk & 0x8000) return;
    SpriteTileAllocator* t = tiles;
    u32 chunk = e->firstChunk;
    do {
        u32 block = chunk >> 7;
        u32 cls = t->blockClass[block];
        u32 used = t->used[block];
        if (used == 64) {
            u32 n = ++t->classLists[0][cls];
            t->classLists[n][cls] = u8(block);
        }
        used -= 1u << cls;
        t->used[block] = u8(used);
        t->freeSlots[block][used] = u8(chunk & 0x7e);
        if (used == 0) {
            t->freeBlocks[++t->freeBlocks[0]] = u8(block);
            u32 c = t->blockClass[block];
            u32 n = t->classLists[0][c];
            u8 last = t->classLists[n][c];
            t->classLists[0][c] = u8(n - 1);
            if (n - 1 != 0) {
                for (u32 k = n; k != 0; --k) {
                    if (t->classLists[k][c] == block) {
                        t->classLists[k][c] = last;
                        break;
                    }
                }
            }
            ResetBlock(t, block);
        }
        chunk = t->links[chunk / 2];
    } while (!(chunk & 0x8000));
    e->lastChunk = u16(chunk);
}

// Tiles for one piece: a chunk from a block of its class (a free block if
// none has room), linked onto the entry, and its tiles queued for upload.
// Out of blocks: the entry is marked and the piece is not consumed.
IWRAM_ARM const u8* SpriteBank::AllocTiles(SpriteOam* e, const u8* piece, const u8* tileData) {  // 0x03001810
    SpriteTileAllocator* t = tiles;
    u32 cls = kTileClass[piece[2] & 15];
    u32 n = t->classLists[0][cls];
    if (n == 0) {
        if (t->freeBlocks[0] == 0) {
            e->control |= kOutOfVram;
            return piece;
        }
        u8 block = t->freeBlocks[t->freeBlocks[0]];
        --t->freeBlocks[0];
        n = 1;
        t->classLists[0][cls] = 1;
        t->classLists[1][cls] = block;
        t->blockClass[block] = u8(cls);
    }
    u32 block = t->classLists[n][cls];
    u32 used = t->used[block];
    u32 count = 1u << cls;
    t->used[block] = u8(used + count);
    if (used + count >= 64) --t->classLists[0][cls];
    u32 chunk = t->freeSlots[block][used] + (block << 7);
    if (e->lastChunk & 0x8000) e->firstChunk = u16(chunk);
    else t->links[e->lastChunk / 2] = u16(chunk);
    e->lastChunk = u16(chunk);
    t->links[chunk / 2] = 0xffff;

    u32 vram = chunk << 4;
    u32 q = uploads->count;
    uploads->count = u16(q + count);
    bool packed = piece[2] & 0x80;
    u32 stride = packed ? 20 : 32;
    const u16* indices = reinterpret_cast<const u16*>(piece + 6);
    for (u32 i = count; i-- != 0;) {
        uploadKinds[q + i] = packed ? 1 : 0;
        uploadSources[q + i] = tileData + stride * indices[i];
        uploads->dst[q + i] = u16(vram + i * 32);
    }
    return piece + 6 + count * 2;
}

// The frame's pieces into the OAM shadow, unless the frame's box is off the
// layer's view (world sprites only). Each piece's palette is moved to the
// front of the slot list, or loaded into the least recently used slot.
IWRAM_ARM void SpriteBank::BuildOam(SpriteOam* e, const TileMap* map, const SpriteFrame* frame) {  // 0x0300147c
    e->paletteSlots = 0;
    e->paletteMask = 0;
    const MapLayer* layer = map ? map->layerData[e->layerIndex] : nullptr;
    bool world = !(e->flags & kScreenFixed) && layer;
    bool flip = false;
    s32 left;
    if (!(e->flags & kFlipped)) {
        s32 x = u16(e->x) - frame->originX;
        if (world) {
            s32 lx = u16(layer->x);
            if (x + frame->widthTiles * 8 < lx || x > lx + 240) return;
            left = x - lx;
        } else {
            left = x;
        }
    } else {
        s32 x = u16(e->x) + frame->originX;
        if (world) {
            s32 lx = u16(layer->x);
            if (x < lx || x - frame->widthTiles * 8 > lx + 240) return;
            left = x - lx;
        } else {
            left = x;
        }
        flip = true;
    }
    s32 top;
    {
        s32 y = u16(e->y) - frame->originY;
        if (world) {
            s32 ly = u16(layer->y);
            if (y + frame->heightTiles * 8 < ly || y > ly + 160) return;
            top = y - ly;
        } else {
            top = y;
        }
    }

    SpriteOamShadow::Entry* out = oam->next;
    SpriteOamShadow::Entry* const end = oam->entries + 128;
    e->oamStart = u16(reinterpret_cast<u8*>(out) - reinterpret_cast<u8*>(oam->entries));
    const u8* f = reinterpret_cast<const u8*>(frame);
    const u8* piece = f + frame->piecesOffset;
    u32 chunk = e->firstChunk;
    SpritePaletteSlots* s = paletteSlots;
    for (;;) {
        if (out != end) {
            u32 attr2 = chunk >> 1;  // tile number
            u32 index = piece[3];
            u32 pal = e->palettes[index];
            u32 slot = s->paletteSlot[pal];
            if (slot == 0xff) {
                // The least recently used slot moves to the front.
                slot = s->tail;
                u8 newTail = s->prev[slot];
                s->tail = newTail;
                s->prev[s->head] = u8(slot);
                s->next[slot] = s->head;
                s->head = u8(slot);
                s->next[newTail] = 0xff;
                s->prev[slot] = 0xff;
                s->paletteSlot[pal] = u8(slot);
                u16 old = s->slotPalette[slot];
                s->slotPalette[slot] = u16(pal);
                if (old != 0xffff) s->paletteSlot[old] = 0xff;
                const u8* colours = reinterpret_cast<const u8*>(pack) + pack->palettesOffset + 4 + pal * 32;
                TaskList* list = Tasks();
                list->flags |= 4;  // sprite palette changed
                REG_DMA3SAD = reinterpret_cast<u32>(colours);
                REG_DMA3DAD = reinterpret_cast<u32>(list->baseSpritePalette + slot * 16);
                REG_DMA3CNT = 0x84000008;
                reinterpret_cast<u8*>(list->system)[0x3c] = 1;  // the system task copies it
                list->system->flags |= 1;
            } else if (s->head != slot) {
                // Move to the front.
                u8 head = s->head;
                s->head = u8(slot);
                u8 nxt = s->next[slot];
                s->next[slot] = head;
                u8 pv = s->prev[slot];
                s->next[pv] = nxt;
                if (nxt != 0xff) s->prev[nxt] = pv;
                else s->tail = pv;
                s->prev[head] = u8(slot);
                s->prev[slot] = 0xff;
            }
            attr2 |= slot << 12;
            e->paletteSlots |= slot << (index * 4);
            e->paletteMask |= u8(1u << index);
            attr2 |= e->layer << 10;
            out->attr2 = u16(attr2);

            u32 shape = piece[2] & 15;
            u32 attrs = (shape & 3) << 30 | (shape >> 2) << 14;  // attr1 size, attr0 shape
            if (e->flags & kSemiTransparent) attrs += 0x400;
            s32 y = piece[1] + top;
            u32 width = piece[5];
            if (y <= 160 && y + 64 >= 0) {
                attrs |= u32(y) & 0xff;
                s32 x = flip ? left - piece[0] - s32(width) : piece[0] + left;
                if (x <= 240 && x + s32(width) >= 0) {
                    attrs |= (u32(x) & 0x1ff) << 16;
                    attrs ^= u32(flip) << 28;  // attr1 horizontal flip
                    *reinterpret_cast<u32*>(out) = attrs;
                    ++out;
                }
            }
        }
        piece += piece[4];
        chunk = tileLinks[chunk / 2];
        if (chunk & 0x8000) break;
    }
    oam->next = out;
    e->oamEnd = u16(reinterpret_cast<u8*>(out) - reinterpret_cast<u8*>(oam->entries));
}

// The queued tiles to sprite VRAM, last first. Packed tiles hold two bits a
// pixel (16 bytes) and a byte per two rows choosing the upper two bits.
IWRAM_ARM void SpriteBank::UploadTiles() {  // 0x03001358 (ROM 0x08064724)
    u32 n = uploads->count;
    if (n == 0) return;
    uploads->count = 0;
    const u32* high = PackedTileHighBits();
    for (; n != 0; --n) {
        const u8* src = uploadSources[n - 1];
        u32* dst = reinterpret_cast<u32*>(gba::VRAM + 0x10000 + uploads->dst[n - 1]);
        if (uploadKinds[n - 1] != 1) {
            const u32* s = reinterpret_cast<const u32*>(src);
            for (u32 i = 0; i < 8; ++i) dst[i] = s[i];
        } else {
            const u32* s = reinterpret_cast<const u32*>(src);
            for (u32 k = 0; k < 4; ++k) {
                u32 hi = high[src[16 + k]];
                dst[2 * k] = ((s[k] >> 2) & 0x33333333) | hi;
                dst[2 * k + 1] = (s[k] & 0x33333333) | hi;
            }
        }
    }
}

// The sprite manager's wrappers used by the game.
SpriteOam* AllocSpriteOam(u16 resource) { return gSpriteManager->bank->Allocate(resource); }
u16 SpritePaletteIndex(u16 resource) { return gSpriteManager->bank->PaletteIndex(resource, 0); }
}  // namespace game
