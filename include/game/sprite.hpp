// Hardware sprites as the game objects use them: created from a sprite resource
// by the sprite manager (0x0805da64 returns it, 0x0805cfd8 creates), animated by
// index, positioned in screen pixels. Only what the hand-converted classes touch
// is modelled; offsets are noted for reference.
#pragma once
#include "game/engine.hpp"

namespace game {

// A point marked on a sprite frame (attachment points, cursor positions...).
struct SpritePoint {
    u8 type;
    s8 x, y;  // pixels from the sprite's origin
};

// A box marked on a sprite frame. Types used by the side-scrolling objects:
// 0 body, 1 attack, 5 the physics body's size.
struct SpriteBox {
    u8 type;
    s8 x, y;   // pixels from the sprite's origin
    u8 width, height;
};

// A frame record in a sprite resource (0x08064360 on the resource table).
// Points double as frame events (SideScrollingCreature: 4 flash, 16 fade in).
// The frame's pieces (hardware sprites) start `piecesOffset` bytes in; each is
// a SpritePiece followed by one u16 tile index per tile.
struct SpriteFrame {
    u16 pieceCount;   // +0x00
    u8 hasHitBox;     // +0x02 number of boxes (TriggerBox only tests it)
    u8 pointCount;    // +0x03
    u8 pointsOffset;  // +0x04 from the start of the record
    u8 piecesOffset;  // +0x05 from the start of the record
    u8 originX;       // +0x06 pixels from the left edge to the sprite's origin
    u8 originY;       // +0x07
    u8 widthTiles;    // +0x08 bounding box in 8-pixel units
    u8 heightTiles;   // +0x09
    u16 sharedTiles;  // +0x0a byte offset in the pack's shared tile table
    u8 boxType;       // +0x0c first box (the one TriggerBox uses)
    s8 offsetX;       // +0x0d
    s8 offsetY;       // +0x0e
    u8 width;         // +0x0f (stored + 1)
    u8 height;        // +0x10 (stored + 1)

    u8 boxCount() const { return hasHitBox; }
    const SpriteBox* boxes() const {
        return reinterpret_cast<const SpriteBox*>(reinterpret_cast<const u8*>(this) + 0x0c);
    }
    const SpritePoint* points() const {
        return reinterpret_cast<const SpritePoint*>(reinterpret_cast<const u8*>(this) + pointsOffset);
    }
};

// One hardware sprite of a frame (6 bytes, then `1 << size class` u16 tile
// indices). Offsets are from the top left of the frame's bounding box.
struct SpritePiece {
    u8 x, y;       // +0, +1
    u8 shape;      // +2 bits 0-1 OAM size, 2-3 OAM shape; bit 7 tiles are packed (20 bytes)
    u8 palette;    // +3 index in the entry's 16 palettes
    u8 size;       // +4 bytes to the next piece
    u8 width;      // +5 pixels
    u16 tiles[1];  // +6
};

// The sprite's entry in the sprite bank (0x48 bytes; pointer at sprite+0x10).
struct SpriteOam {
    u8  usedIndex;    // +0x00 position in the bank's used list
    u8  priority;     // +0x01 draw order among HUD sprites (gauges 1, digits 10); capped at 32
    u8  layerIndex;   // +0x02 background layer it is drawn with
    u8  paletteMask;  // +0x03 the palettes the last OAM build used (bit per index)
    // +0x04..0x07 speed the sprite engine moves it by each frame: whole and
    // fraction parts of |v|, with the sign in flags (see SetSpeed in effects.cpp).
    u8  speedXFraction, speedX;
    u8  speedYFraction, speedY;
    u8  animation;    // +0x08
    u8  frame;        // +0x09 (see Sprite::Frame for the displayed one)
    u8  animSpeed;    // +0x0a timer steps per frame (0x100 = one animation frame)
    u8  frameTimer;   // +0x0b
    u8  flags;        // +0x0c Sprite::kFlipped .. kFree
    u8  xFraction;    // +0x0d
    s16 x;            // +0x0e screen pixels
    u8  control;      // +0x10 Sprite::kHeld, kScaledTimer, kStopped, kControl40; bit 4 needs tiles, bit 5 out of VRAM
    u8  yFraction;    // +0x11
    s16 y;            // +0x12 screen pixels
    u8  unknown_14;
    u8  layer;        // +0x15 OAM priority against the backgrounds (0-3)
    u16 lastDrawn;    // +0x16 animation | frame << 8 of the last OAM build
    u16 firstChunk;   // +0x18 its VRAM tiles: a chain through the allocator's links
    u8  unknown_1a[2];
    u16 resource;     // +0x1c
    u16 lastChunk;    // +0x1e bit 15 set: none
    u32 paletteSlots; // +0x20 hardware palette of each index, a nibble each
    u16 palettes[16]; // +0x24 pack palette ids (from the resource)
    u16 oamStart;     // +0x44 its entries in the OAM shadow (byte offsets)
    u16 oamEnd;       // +0x46
};

class Sprite;
struct TileMap;
struct TaskList;

// The sprite resource pack (resource kind 0x10004 magic).
struct SpritePack {
    u32 magic;              // +0x00 0x10004
    u16 count;              // +0x04 sprite resources
    u16 palettesOffset;     // +0x06 {u16 count, u16, then 16 colours per palette}
    u16 sharedTilesOffset;  // +0x08 table of u32 offsets for frames without their own tiles
    u16 unknown_0a;
    u32 offsets[1];         // +0x0c each resource, from the pack (compressed or stored)
};

// The VRAM tile allocator (0xcbc bytes): sprite VRAM is 16 blocks of 64 tiles;
// a block serves one size class (1 << class tiles). A chunk id is the tile
// number times two (block << 7 | slot).
struct SpriteTileAllocator {
    u8  freeBlocks[17];     // +0x000 [0] count, then a stack of block numbers
    u8  unknown_11[3];
    u8  blockClass[16];     // +0x014
    u8  classLists[17][8];  // +0x024 [0][c] blocks of class c with room, [k][c] the k-th
    u8  used[16];           // +0x0ac tiles taken in each block
    u8  freeSlots[16][64];  // +0x0bc a stack of free slots per block, indexed by `used`
    u16 links[1024];        // +0x4bc next chunk of the same sprite (bit 15: end)
};

// The sixteen hardware sprite palettes, most recently used first.
struct SpritePaletteSlots {
    u8  head, tail;
    u8  next[16];          // +0x02
    u8  prev[16];          // +0x12
    u16 slotPalette[16];   // +0x22 pack palette in each slot (0xffff none)
    u8  paletteSlot[2];    // +0x42 slot of each pack palette (0xff none), one per palette
};

// The OAM shadow: a write pointer and 128 entries (0x404 bytes).
struct SpriteOamShadow {
    struct Entry { u16 attr0, attr1, attr2, unused; };
    Entry* next;
    Entry entries[128];
};

// Tiles waiting for the next VBlank (0x802 bytes).
struct SpriteUploads {
    u16 count;
    u16 dst[1024];  // offsets from 0x06010000
};

// The sprite resources and the OAM shadow (the object at sprite manager +4,
// 0x3c bytes; 0x08063b28 .. 0x08064c00, src/engine/sprite_bank.cpp).
struct SpriteBank {
    SpriteBank(u16 resource, u8 mode, u16 count);          // 0x0805ea54 -> 0x08063b28
    ~SpriteBank();                                         // 0x0805ea84 -> 0x08063ba0 (unused)

    SpriteOam* Allocate(u16 resource);                     // 0x08063e2c
    void Free(SpriteOam* oam);                             // 0x08063eca
    const SpriteFrame* Frame(const SpriteOam* oam);        // 0x08064360: current frame
    u8 FrameCount(const SpriteOam* oam);                   // 0x080643c4: of the current animation
    u16 FrameWidth(const SpriteOam* oam);                  // 0x080643d6
    u16 FrameHeight(const SpriteOam* oam);                 // 0x080643ea
    u8 FrameDelay(const SpriteOam* oam);                   // 0x080643fe: frames per frame
    void UsePalette(SpriteOam* oam, u16 resource);         // 0x08063e8c
    u16 PaletteIndex(u16 resource, u32 index);             // 0x08063eba: pack palette id
    const u16* PaletteColours(const SpriteOam* oam, u32 index);  // 0x08064410 (unused)
    void ForEachOam(void (*fn)(SpriteOam*));               // 0x08063fa6
    IWRAM_CALL void Draw(TileMap* map);                               // 0x08063f0c
    void Clear();                                          // 0x08063bfc
    void VBlank();                                         // 0x08064440

    u8 vblanks;                  // +0x00 counted by VBlank
    u8 lastDrawVblanks;          // +0x01 its value at the last Draw
    u8 unknown_02[2];
    const SpritePack* pack;      // +0x04
    const u8** resources;        // +0x08 by resource id; byte 0 = animation count
    SpriteOam* entries;          // +0x0c
    u16* freeList;               // +0x10 [0] top (bytes), then entry offsets
    u16* usedList;               // +0x14 [0] count, then entry offsets
    SpriteTileAllocator* tiles;  // +0x18
    u16* tileLinks;              // +0x1c tiles->links
    SpritePaletteSlots* paletteSlots;  // +0x20
    SpriteOamShadow* oam;        // +0x24
    const u8** uploadSources;    // +0x28 1024
    u8* uploadKinds;             // +0x2c 1024: 1 packed tile
    SpriteUploads* uploads;      // +0x30
    u8* order;                   // +0x34 [0x80] first entry of each draw priority, [0x80 + i] next
    u8* taskFlags;               // +0x38 &gTasks->flags (the ROM keeps the list's +4)

 private:
    struct FrameRef {
        const u8* resource;
        const u8* animation;
        const SpriteFrame* frame;
    };
    void Init(u16 resource, u8* tasks, u8 mode, u16 count);  // 0x08063b28
    void Destroy();                                        // 0x08063ba0
    void LoadPack(u16 resource);                           // 0x08063d28
    void FreeResources();                                  // 0x08063c50
    void CreateEntries(u16 count);                         // 0x08063d70
    void CreateOam();                                      // 0x08063dcc
    void CreateTileAllocator(u8 mode);                     // 0x08063ce0
    void CreateUploadQueue();                              // 0x08063cfa
    void CreatePaletteSlots(u8* tasks);                    // 0x08063c74
    void ClearOrder();                                     // 0x08063e0c
    IWRAM_CALL void SortByPriority();                                 // 0x08063fce
    IWRAM_CALL bool ReleaseIfFlagged(SpriteOam* oam);                 // 0x08063f90
    IWRAM_CALL void UpdateTiles(SpriteOam* oam, const TileMap* map);  // 0x0806426a
    IWRAM_CALL bool Reload(SpriteOam* oam, FrameRef* ref);            // 0x080642e8
    IWRAM_CALL void Animate(SpriteOam* oam);                          // 0x080641dc
    IWRAM_CALL static void Move(SpriteOam* oam);                      // 0x0806400c
    IWRAM_CALL bool FrameOf(const SpriteOam* oam, FrameRef* ref);     // 0x08064372
    IWRAM_CALL void HideRest();                                       // 0x08064422
    SpriteOam* EntryAt(u16 offset) {
        return reinterpret_cast<SpriteOam*>(reinterpret_cast<u8*>(entries) + offset);
    }
    TaskList* Tasks() { return reinterpret_cast<TaskList*>(taskFlags - 4); }
    // The IWRAM routines (ARM, copied there by the constructor).
    IWRAM_CALL void FreeTiles(SpriteOam* oam);                        // 0x03001960 (ROM 0x08064060)
    IWRAM_CALL const u8* AllocTiles(SpriteOam* oam, const u8* piece, const u8* tileData);  // 0x03001810 (ROM 0x080645d4)
    IWRAM_CALL void BuildOam(SpriteOam* oam, const TileMap* map, const SpriteFrame* frame);  // 0x0300147c (ROM 0x08064868)
    IWRAM_CALL void UploadTiles();                                    // 0x03001358 (ROM 0x08064724)
};

// Set while the sprite engine runs (bit 0) and while a built OAM shadow
// waits for VBlank (bit 1); 0x03001354.
extern u8 gSpriteEngineFlags;
bool SpriteOamPending();  // 0x08063bec (unused)

// The sprite manager at 0x02000004 (8 bytes).
struct SpriteManager {
    u32 unknown_0;
    SpriteBank* bank;  // +4
    SpriteManager() : bank(nullptr) {}  // 0x0805eab4
    ~SpriteManager() {}                 // 0x0805eabc
    void Clear();                       // 0x0805ead4
    void Draw();                        // 0x0805eae0
    u8 UsedOamCount();                  // 0x0805eb14
};
extern SpriteManager* gSpriteManager;  // 0x02000004

// Told by a sprite (list at sprite +0; vptr at +4 of the listener).
class SpriteListener {
 public:
    virtual void OnAnimationEnd(Sprite* s) = 0;                        // slot 0
    virtual void OnFramePoint(Sprite* s, const SpritePoint* point) = 0;  // slot 1
};

// A run of the boxes or points of a frame.
struct SpriteBoxRange { const SpriteBox* box; u8 left; };      // 5-byte records
struct SpritePointRange { const SpritePoint* point; u8 left; };  // 3-byte records

// A hardware sprite (0x24 bytes from the pool at 0x03001334, vtable
// 0x02005dd4). Every sprite is in the list at 0x03002138 (node at +8).
class Sprite {
 public:
    // SpriteOam::flags
    static constexpr u8 kFlipped = 1u << 0;   // facing left
    static constexpr u8 kFinished = 1u << 3;  // the animation reached its end
    static constexpr u8 kHidden = 1u << 4;
    static constexpr u8 kSpeedXNegative = 1u << 1;
    static constexpr u8 kSpeedYNegative = 1u << 2;
    static constexpr u8 kScreenFixed = 1u << 5;  // not moved by the camera (inferred)
    static constexpr u8 kFlag20 = kScreenFixed;
    static constexpr u8 kFlag40 = 1u << 6;    // set from level data; meaning not recovered
    static constexpr u8 kFree = 1u << 7;      // OAM entry released
    // SpriteOam::control
    static constexpr u8 kHeld = 1u << 1;
    static constexpr u8 kScaledTimer = 1u << 2;  // frame delay scaled by the speed
    static constexpr u8 kStopped = 1u << 3;
    static constexpr u8 kControl40 = 1u << 6;    // set by the constructors; meaning not recovered

    // 0x0805cfd8 in a block from the sprite pool (0x0805da64). May return
    // null. worldSpace is set only by the side-scrolling objects.
    static Sprite* Create(u16 resource, Fixed x = 0, Fixed y = 0, bool worldSpace = false);
    // 0x0805d0b8: with the background layer, OAM priority and draw order.
    static Sprite* Create(u16 resource, Fixed x, Fixed y, u8 layerIndex, u8 layer, u8 drawOrder,
                          u8 worldSpace);
    Sprite(u16 resource, Fixed x, Fixed y, bool worldSpace);                    // 0x0805cfd8
    Sprite(u16 resource, Fixed x, Fixed y, u8 layerIndex, u8 layer, u8 drawOrder,
           bool worldSpace);                                                    // 0x0805d0b8
    static void* operator new(decltype(sizeof 0), void* p) { return p; }
    static void operator delete(void* p);  // 0x0805da78: back to the pool
    void Release() { delete this; }

    // Virtual slots (vtable 0x02005dd4).
    virtual void Slot0() {}                 // 0x0806a038
    virtual void HideCounted();             // 0x0805df0c (slot 1): hiding nests
    virtual void ShowCounted();             // 0x0805df2c (slot 2)
    virtual void Hold();                    // 0x0805dd78 (slot 3): holding freezes the animation
    virtual void Unhold();                  // 0x0805dd54 (slot 4)
    virtual ~Sprite();                      // 0x0805d1c4 (slot 5)
    virtual void Update() { Step(); }       // 0x0805e02c (slot 6)
    virtual void Slot7() {}                 // 0x0805d814

    const SpriteFrame& CurrentFrame() const;   // 0x0805db18 + 0x08064360
    void SetAnimation(u8 n);                   // 0x0805d298: restarts it only if it changes
    // 0x0805d230: set the animation number without resetting the frame (scales
    // the frame timer when the sprite runs at another speed).
    void SelectAnimation(u8 n);
    void RestartAnimation(u8 n);               // 0x0805d2bc: always restarts
    void SetFrame(u8 n);                       // 0x0805d2d8: clamped to the last frame
    void ResetFrame() { SetFrame(0); }         // 0x0805d384
    void SetLastFrame();                       // 0x0805daf0
    u8   AnimationCount() const;               // 0x0805d350
    u8   FrameCount() const;                   // 0x0805ded0
    u8   FrameCountOf(u8 animation);           // 0x0805de70
    const SpriteBox* FirstBox() const;         // 0x0805d96c: null without boxes
    u8   Width() const;                        // current frame's first box width
    u16  FrameWidth() const;                   // 0x0805de38
    u16  FrameHeight() const;                  // 0x0805de1c
    u8   FrameDelay() const;                   // 0x0805de54
    u8   Frame() const;                        // 0x0805d390: frame being shown
    u8   Animation() const { return oam_->animation; }  // 0x0805dd4c
    u8   FrameHeightTiles() const;             // 0x0805db58: byte 9 of the frame record
    u8   FrameWidthTiles() const;              // 0x0805db74: byte 8 of the frame record
    // 0x0805d314: the frame's rectangle around the origin: {left, top, right, bottom}.
    void FrameBounds(s32 out[4]) const;
    Entity::Position FrameOrigin() const;      // 0x0805db90: bytes 6, 7 of the frame record
    void Step();                               // 0x0805d398: frame events after the engine ran it

    // Frame points and boxes.
    bool FindPoint(u8 type, Entity::Position* out);    // 0x0805d818
    bool HasPoint(u8 type);                            // 0x0805d8fc
    bool PointFromOrigin(u8 type, Entity::Position* out);  // 0x0805d880: mirrored when flipped
    bool HasBox(u8 type);                              // 0x0805d910
    SpriteBoxRange Boxes() const;                      // 0x0805dbc0
    SpritePointRange Points() const;                   // 0x0805dc50 / 0x0805dc90
    SpritePointRange PointsFrom(u8 type) const;        // 0x0805dbec: from the first of a type

    // Speed: 0x100 normal; scales the frame delays.
    void SetSpeed(Fixed speed);                        // 0x0805da30
    void ResetSpeed() { SetSpeed(0x100); }             // 0x0805da20
    static void SetGlobalSpeed(Fixed speed);           // 0x0805da40: every OAM entry

    bool held() const { return holdCount_ != 0; }      // 0x0805dd8c
    void Stop();                                       // 0x0805dd28
    void Resume() { oam_->control &= ~kStopped; }      // 0x0805dd40
    bool stopped() const { return oam_->control & kStopped; }  // 0x0805dd1c
    void SetControl40Cleared(bool on);                 // 0x0805dcd0
    bool flag40() const { return oam_->flags >> 6 & 1; }  // 0x0805dcf0
    void SetFlag40(bool on);                           // 0x0805dcfc
    bool notifyEnd() const { return notifyEnd_; }      // 0x0805dcc0
    void set_notifyEnd(bool v) { notifyEnd_ = v; }     // 0x0805dcc4
    bool notifyPoints() const { return notifyPoints_; }   // 0x0805dcc8
    void set_notifyPoints(bool v) { notifyPoints_ = v; }  // 0x0805dccc
    void SetWorldSpace(bool on);                       // 0x0805df74: clears kScreenFixed
    void SetScreenFixed(bool on);                      // 0x0805df94
    bool worldSpace() const { return !(oam_->flags & kScreenFixed); }  // 0x0805dfb4
    void FaceRight() { oam_->flags &= ~kFlipped; }     // 0x0805dfc4
    bool facingRight() const { return !(oam_->flags & kFlipped); }  // 0x0805dfd0
    bool flipped() const { return oam_->flags & kFlipped; }         // 0x0805dfdc
    void FaceLeft() { oam_->flags |= kFlipped; }       // 0x0805dfe8
    void SetFacingRight(bool right);                   // 0x0805dff4
    void Turn() { oam_->flags ^= kFlipped; }           // 0x0805e018
    u16 resource() const { return oam_->resource; }    // 0x0805e024
    u8 drawOrder() const { return oam_->priority; }    // 0x0805dd9c
    void set_drawOrder(u8 v) { oam_->priority = v; }   // 0x0805dda4
    u8 layer() const { return oam_->layer; }           // 0x0805ddfc
    void set_layer(u8 v) { oam_->layer = v; }          // 0x0805de04
    u8 layerIndex() const { return oam_->layerIndex; } // 0x0805de0c
    void set_layerIndex(u8 v) { oam_->layerIndex = v; }  // 0x0805de14
    void UsePaletteOf(u16 resource);   // 0x0805db38
    void UseOwnPalette();              // 0x0805db1c

    Fixed x() const { return x_; }     // 0x0805ddf8
    Fixed y() const { return y_; }     // 0x0805dde4
    const Entity::Position* position() const {   // 0x0805ddd0
        return reinterpret_cast<const Entity::Position*>(&x_);
    }
    void SetPosition(const Entity::Position& p) { SetFixedPosition(p.x, p.y); }  // 0x0805ddac
    void SetScreenX(s32 px) { x_ = ToFixed(px); oam_->x = s16(px); oam_->xFraction = 0; }
    // Position in 24.8 screen coordinates (the fraction goes to the OAM shadow too).
    void SetFixedPosition(Fixed x, Fixed y) { SetFixedX(x); SetFixedY(y); }
    void SetFixedX(Fixed x) { x_ = x; oam_->x = s16(x >> 8); oam_->xFraction = u8(x); }  // 0x0805dde8
    void SetFixedY(Fixed y) { y_ = y; oam_->y = s16(y >> 8); oam_->yFraction = u8(y); }  // 0x0805ddd4
    void SetScreenY(s32 px) { y_ = ToFixed(px); oam_->y = s16(px); oam_->yFraction = 0; }
    // SetHidden() resets the nesting count.
    void SetHidden(bool hidden) {  // 0x0805defc / 0x0805deec
        hidden_ = hidden;
        oam_->flags = hidden ? (oam_->flags | kHidden) : (oam_->flags & ~kHidden);
    }
    bool hidden() const { return hidden_ != 0; }   // 0x0805df50
    bool visible() const { return hidden_ == 0; }  // 0x0805df60
    u8 holdCount() const { return holdCount_; }
    SpriteOam* oam() { return oam_; }
    ObjectList& listeners() { return listeners_; }

 private:
    void Init(u16 resource, Fixed x, Fixed y, bool worldSpace);
    void NotifyAnimationEnd();                        // 0x0805d414
    void NotifyFramePoint(const SpritePoint* point);  // 0x0805d610

    ObjectList listeners_;  // +0x00 SpriteListeners
    u32 node_;              // +0x08 entry in the sprite list (vptr at +0x0c)
    SpriteOam* oam_;        // +0x10
    Fixed x_;               // +0x14
    Fixed y_;               // +0x18
    u8 holdCount_ = 0;      // +0x1c how many holders froze it
    u8 hidden_ = 0;         // +0x1d
    u8 notifyEnd_ = 1;      // +0x1e
    u8 notifyPoints_ = 0;   // +0x1f
    Fixed speed_ = 0x100;   // +0x20
};

bool InitSpriteResources();     // 0x0805da8c: the pool of 128 sprites
void ShutdownSpriteResources(); // 0x0805dab4

// Layer for HUD sprites (0x0800575c -> 0x08005758): always 0 in this build.
inline u8 HudSpriteLayer() { return 0; }

}  // namespace game
