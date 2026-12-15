// Palette fades: the task the engine runs each frame (0x0805f248..0x0805f354) and
// the screen fader object at 0x02000008 that wraps one such task.
#pragma once
#include "game/engine.hpp"

namespace game {

using Rgb15 = u16;  // GBA colour: r | g << 5 | b << 10
constexpr Rgb15 MakeRgb15(u8 r, u8 g, u8 b) { return Rgb15(r | (g << 5) | (b << 10)); }

struct TaskList;

// The header every task in the task list starts with (0x08063480 allocates
// one; the list calls `callback` each frame while flag bit 0 is set).
struct Task {
    void (*callback)(TaskList* list, Task* task);  // +0x00 (the ROM passes the list's +4)
    u16 index;   // +0x04 position in the table
    u16 flags;   // +0x06 bit 0 runs, bit 1 release (freed by the next Run); priority << 2
    static void* operator new(decltype(sizeof 0), void* p) { return p; }
};

// A palette fade running in the engine's task list (0x30 bytes). The level
// goes from `from` to `to` (0x10000 = all the way) in `frames` frames.
class PaletteFadeTask : public Task {
 public:
    // 0x08063480 + 0x0805f248, task callback 0x0805f354. Lower priorities run
    // first (the screen fader uses 0, 1 and 3; fade actions 4).
    static PaletteFadeTask* Allocate(u8 priority = 4);
    PaletteFadeTask();                           // 0x0805f248
    void Release();                              // freed by the task list (see TaskList)
    // 0x0805f278 (mode 0): towards a colour.
    void FadeTo(Rgb15 colour, u32 frames, s32 from, s32 to, bool sprites, bool background);
    // 0x0805f2a0 (mode 1): towards the palette of a sprite resource.
    void FadeFrom(u32 resource, u32 frames, s32 from, s32 to, bool sprites, bool background);
    void Reverse(u32 frames);                    // 0x0805f2f4: swap direction and restart
    bool finished() const { return finished_ != 0; }
    void set_paused(bool p) { paused_ = p; }
    static void Run(TaskList* list, Task* task);  // 0x0805f354 -> 0x0805f368

 private:
    static constexpr u8 kChanged = 1u << 0;
    static constexpr u8 kRelease = 1u << 1;
    void Restart(u32 frames);                       // 0x0805f2c8
    void UpdateState();                             // 0x0805f308
    void Tick(TaskList* list);                      // 0x0805f368
    void BlendTowards(u16* palette, Rgb15 colour);  // 0x0805f464
    void BlendFromResource(u16* palette);           // 0x0805f534

    u8  finished_ = 0;     // +0x08
    u8  unknown_9[3];
    u8  paused_ = 0;       // +0x0c
    u8  unknown_d[3];
    Rgb15 colour_ = 0;     // +0x10 (u32 in the ROM)
    u32 resource_ = u32(-1);  // +0x14
    u8  sprites_ = 0;      // +0x18 fade the sprite palettes
    u8  background_ = 0;   // +0x19 fade the background palettes
    s32 from_ = 0;         // +0x1c
    s32 level_ = 0;        // +0x20
    s32 to_ = 0;           // +0x24
    s32 step_ = 0;         // +0x28
    u32 mode_ = 0;         // +0x2c 0 colour, 1 resource palette
};

// A palette colour cycle running in the task list (0x28 bytes, callback
// 0x0805f720): colours 1..count-1 of a 16-colour palette blend towards the
// next one and rotate by one every `period` frames.
class PaletteCycleTask : public Task {
 public:
    static PaletteCycleTask* Allocate();  // 0x08063480 + 0x0805f688
    PaletteCycleTask();                   // 0x0805f688
    void Release() { flags |= 1u << 1; }
    // 0x0805f6a0: on background palette `row`.
    void Start(u32 period, u32 row, u32 count);
    // 0x0805f6e0 (never called): on sprite palette `row`.
    void StartOnSprites(u32 period, u32 row, u32 count);
    void set_paused(bool p) { paused_ = p; }
    static void Run(TaskList* list, Task* task);  // 0x0805f720 -> 0x0805f734

 private:
    void Tick(TaskList* list);

    u8 unknown_8 = 0;
    u8 unknown_9[3];
    u8 running_ = 0;   // +0x0c
    u8 paused_ = 0;    // +0x0d
    u8 unknown_e[2];
    u32 count_ = 0;    // +0x10
    u32 row_ = 0;      // +0x14
    u32 target_ = 0;   // +0x18 2 background, 1 sprites
    s32 blend_ = 0;    // +0x1c 0..0x10000 towards the next colour
    s32 step_ = 0;     // +0x20 per frame
    u32 offset_ = 0;   // +0x24 how far the colours have rotated
};

// The task list (0x02000024, 0x28 bytes): from +4 the task manager
// (src/engine/task_manager.cpp; its functions take the list's +4) with the
// palette shadows the palette tasks work on. The dirty masks say which
// 16-colour rows to copy to the hardware (0xffff: all).
struct TaskList {
    struct Table {
        u16 capacity;
        u16 count;
        Task* tasks[1];  // highest priority first
    };
    // A list of u16 pairs a task fills (12 bytes, inside the system task).
    struct RangeList {
        u32 flag;           // +0 (the system task: its fader runs)
        u16 capacity;       // +4
        u16 used;           // +6
        struct Entry { u8 unknown_0[4]; u16 a, b; }* entries;  // +8
    };
    struct RangeLists {
        u16 capacity;
        u16 count;
        RangeList* lists[1];
    };
    TaskList();                // 0x0805fb1c
    ~TaskList();               // 0x0805fb30
    void Run();                // 0x0805fb50
    Task* Add(u32 size, void (*callback)(TaskList*, Task*), u32 priority);  // 0x08063480
    void Remove(Task* task);   // 0x080635f0: frees it
    void Flush();              // 0x08063938: copy the dirty palette rows (VBlank)

    u8  unknown_0[4];
    u8  flags;                 // +0x04 bit 1 while the sprite palette is being restored
    u8  unknown_5;
    u16 bgDirty;               // +0x06
    u16 objDirty;              // +0x08
    u8  unknown_a[2];
    u16* basePalette;          // +0x0c the 256 background colours as loaded
    u16* palette;              // +0x10 shadow of the 256 background colours
    u16* baseSpritePalette;    // +0x14
    u16* spritePalette;        // +0x18
    RangeLists* rangeLists;    // +0x1c
    Table* table;              // +0x20
    Task* system;              // +0x24 priority 0x80, callback 0x08067004
};
extern TaskList* gTasks;
// Releasing a fade task also resets the task list's two dirty masks.
inline void PaletteFadeTask::Release() {
    flags |= kRelease;
    gTasks->objDirty = 0xffff;
    gTasks->bgDirty = 0xffff;
}

// The full-screen fader (0x02000008).
class ScreenFader {
 public:
    ScreenFader() = default;                    // 0x0800220c
    // 0x08002470, each frame: a finished fade-in or flash is released, or
    // turned round once if it was asked to hold; once a colour fade has
    // finished (and is not reversing) the other two are released.
    void Update();
    void ReleaseAll();                          // 0x080023b4 (the fade-in and flash)
    void FadeToNormal(u32 frames);              // 0x08002240: reverse the current fade
    void FadeToColour(u32 frames, Rgb15 colour);  // 0x08002258
    bool ColourFadeDone() const;                // 0x080022b4: a FadeToColour finished
    bool NormalFadeDone() const;                // 0x08002298: a FadeToNormal finished
    void WaitForFade();                         // 0x080022d0: run tasks and wait for VBlank until done
    void Flash();            // 0x08002354: white for one frame (animation event 4)
    void FadeInFromBlack();  // 0x080022fc: over 45 frames (animation event 16)
    void PauseFades();                          // 0x08002514: pause both of its fade tasks
    void ResumeFades();                         // 0x08002530

 private:
    void EnsureColourTask();                    // 0x08002408
    void ReleaseColourTask();                   // 0x0800243c
    u8  unknown_0[4];
    PaletteFadeTask* fadeIn_ = nullptr;   // +0x04 FadeInFromBlack
    u8  fadeInHold_ = 0;                  // +0x08
    PaletteFadeTask* flash_ = nullptr;    // +0x0c Flash
    u8  flashHold_ = 0;                   // +0x10 turn round after 50 frames
    PaletteFadeTask* colour_ = nullptr;   // +0x14 FadeToColour / FadeToNormal
    u8  reversing_ = 0;                   // +0x18 a FadeToNormal is running
};
extern ScreenFader* gScreenFader;

extern u8 gGamePaused;  // 0x030020c8

// REG_DISPCNT background enables (layer 0-3, 4 = sprites; inferred from the bits).
bool IsLayerEnabled(u8 layer);  // 0x08060d9c
void EnableLayer(u8 layer);     // 0x08060cf4
void DisableLayer(u8 layer);    // 0x08060d48

// 0x08060bb0: REG_BLDCNT = 0x40 (mode 1) or 0 (mode 0).
void SetBlendMode(u32 mode);

// The pieces of one frame, for code that runs its own loop while the world is
// paused (dialogue). The engine's main loop does the same.
void DrawSprites();     // 0x0805eae0 on the sprite manager (0x02000004)
void RunTasks();        // 0x0805fb50 on gTasks
void RefreshDisplay();  // slot 0 of the display's sub-object at +0x48 (0x02000000; inferred)
void WaitForVBlank();   // 0x080671a0: SWI 5 (VBlankIntrWait)
// The list of every sprite (0x03002138): hide / show each (counted; the play
// screen's pause), or hold / release their animations (never called).
void HideAllSprites();     // 0x0805e264 (sprite slot 1)
void ShowAllSprites();     // 0x0805e460 (slot 2)
void HoldAllSprites();     // 0x0805e65c (slot 3)
void UnholdAllSprites();   // 0x0805e858 (slot 4)

// 0x08060bd4 / 0x08060c50: blend target settings for a background layer and
// for the sprites (the menu's fade sets 2 on every layer and 1 on sprites;
// meaning inferred).
void SetBlendLayer(u8 layer, u8 target);
void SetBlendSprites(u8 target);
void ClearBlendLayer(u8 layer, u8 target);  // 0x08060c78
// 0x08060b9c: REG_BLDALPHA = evb << 8 | eva.
void SetBlendAlpha(u8 evb, u8 eva);

// A background layer's automatic scrolling (state pointer at +0; x flags at
// +0x18, y flags at +0x1c, bit 2 enabled, bit 1 negative; speeds at +0x20/+0x22).
class BackgroundLayer {
 public:
    BackgroundLayer(const void* state, u32 index) : state_(state), index_(index) {}  // 0x0805c8a0
    void EnableAutoScrollX();          // 0x0805c8a8
    void EnableAutoScrollY();          // 0x0805c8b4
    void DisableAutoScrollX();         // 0x0805c8c0
    void DisableAutoScrollY();         // 0x0805c8cc
    void SetAutoScrollSpeedX(Fixed v); // 0x0805c8d8
    void SetAutoScrollSpeedY(Fixed v); // 0x0805c914
    Fixed ScrollX() const;             // 0x08069610
    Fixed ScrollY() const;             // 0x08069604
    // Byte 0 of the map the layer shows (**this): its width in 32-pixel
    // blocks.
    u8 MapWidthBlocks() const;
    u8 MapHeightBlocks() const;  // byte 1
    const void* state() const { return state_; }  // 0x0805c980
    Fixed AutoScrollSpeedX() const;   // 0x0805c950 (negative when flag bit 1 is set)
    Fixed AutoScrollSpeedY() const;   // 0x0805c968
    // 0x0805c984: enable both directions and set the scroll offsets (state
    // +0x19/+0x1a and +0x1d/+0x1e).
    void StartAutoScroll(Fixed x, Fixed y);
    void Show();                      // 0x0805c9b0: EnableLayer(index)
    void Hide();                      // 0x0805c9bc: DisableLayer(index)

 private:
    const void* state_;  // +0
    u32 index_;          // +4
};

// The tile map engine (0x080618b8..0x08062630; src/engine/tile_map.cpp).
// A map set is a resource of the pack whose +0xc holds one offset per level;
// a level's header gives the layer count (+0), the collision layer (+2), the
// collision block map and block attributes (+4, +8), the LevelMap's attribute
// table (+0xc), the tile animations (+0x10), the placed objects (+0x14), the
// palette (+0x18) and, from +0x1c, one 0x30-byte record per layer.

// A layer as loaded (0x34 bytes, the layers in one allocation). The tiles go
// straight to VRAM; the map is a grid of 32x32-pixel blocks of 4x4 tiles.
struct MapLayer {
    u8  widthBlocks;     // +0x00
    u8  heightBlocks;    // +0x01
    u16 blockCount;      // +0x02
    u16 speedX;          // +0x04 8.8: how far it scrolls per pixel of camera
    u16 speedY;          // +0x06
    u16 charOffset;      // +0x08 tile data offset in VRAM
    u16 screenOffset;    // +0x0a
    u16 control;         // +0x0c BGxCNT (screen size 0: 32x32 tiles, drawn by edges)
    u8  bg;              // +0x0e which background it is
    u8  pad_0f;
    u8  maxXFrac;        // +0x10 the scroll limit (wrapping layers: modulo)
    u8  maxYFrac;        // +0x11
    u8  unknown_12[2];
    u16 maxX;            // +0x14
    u16 maxY;            // +0x16
    // +0x18 and +0x1c are read as one word too: the flags in the low byte,
    // the position (24.8, pixels in the top half) above them.
    u8  flagsX;          // +0x18 bit 0 wraps, bit 1 moves back (left / up), bit 2 auto-scrolls
    u8  xFrac;           // +0x19
    u16 x;               // +0x1a
    u8  flagsY;          // +0x1c
    u8  yFrac;           // +0x1d
    u16 y;               // +0x1e
    u16 autoSpeedX;      // +0x20 8.8 per frame; set from the camera step unless auto-scrolling
    u16 autoSpeedY;      // +0x22
    u16 prevX;           // +0x24 x before this frame's move
    u16 prevY;           // +0x26
    u16* blockMap;       // +0x28 one entry per block: index in blocks and flips
    u16* blocks;         // +0x2c 16 screen entries per block
    u8  unknown_30[4];
};

// The collision layer's blocks (12 bytes): one attribute byte per tile.
struct MapAttributes {
    u8 layer;            // +0 the layer collision follows
    u8 widthBlocks;      // +1
    u8 heightBlocks;     // +2
    u8 pad;
    u8* blockMap;        // +4 one byte per block
    u8* blockAttributes; // +8 16 bytes per block
};

// Animated tiles (0x14 bytes): each entry plays a script that copies tiles
// into a layer's character data.
struct TileAnimation {
    struct State {       // 8 bytes, loaded from the level
        u8 frame;        // +0
        u8 sequence;     // +1
        u8 speed;        // +2 added to timer each frame; a frame passes on overflow
        u8 timer;        // +3
        u8 flags;        // +4 bit 0 running
        u8 layer;        // +5
        u8 pad[2];
    };
    struct Source {
        const u8* script; // sequences: u8 count, then u16 offsets from +8
        const u8* tiles;  // tile data the frames copy from
    };
    u8 count;            // +0x00
    u8 pad;
    u16 charBase[5];     // +0x02 each layer's charOffset
    State*  states;      // +0x0c
    Source* sources;     // +0x10
};

// 0x08061a14, never called: restart an animation on another sequence.
void SetTileAnimationSequence(TileAnimation* a, u32 index, u32 sequence);

struct TileMap {
    s16 left;                 // +0x00 camera position in pixels (display +0x0c)
    s16 top;                  // +0x02
    u8  videoMode;            // +0x04 DISPCNT bits 0-2, from the level header's byte 1
    u8  unknown_05[3];
    u8  stepSign;             // +0x08 bit 0 x negative, bit 1 y negative
    u8  stepXFrac;            // +0x09 |step.x| & 0xff
    u16 stepX;                // +0x0a |step.x| >> 8
    u8  layerCount;           // +0x0c
    u8  stepYFrac;            // +0x0d
    u16 stepY;                // +0x0e
    MapLayer* layerData[4];   // +0x10
    MapAttributes* attributes;  // +0x20 null when the level has none
    TileAnimation* animation; // +0x24 given to 0x08061a24 by Display::RespawnRefresh
    const u8* objects;        // +0x28 map objects (src/engine/map_objects.cpp): u8 count, 8-byte states at *(+4)
    BackgroundLayer* layers[4];  // +0x2c (display +0x38)

    // The camera's scroll limit: the least over the layers that do not wrap
    // of (layer size - screen) / layer speed; -1 when every layer wraps.
    static s16 WidthOf(u32 mode, u32 level);    // 0x08062012
    static s16 HeightOf(u32 mode, u32 level);   // 0x08061fca
    // 0x08061ec8: load a level; palettes + 8 holds where the palette goes.
    void Load(void* palettes, u32 mode, u32 level);
    void Unload();                              // 0x08061f30
    u8 Attribute(u32 x, u32 y);                 // 0x0806197e: x, y in pixels
    void UpdateLayerPositions();                // 0x080620e2: from left/top
    void Scrolled();                            // 0x0806257e
    // 0x08062348: move the layers by this frame's step (+8), keep them in
    // range and draw the tile columns and rows that came into view.
    void Draw();
    void ApplyScroll();                         // 0x080625fe: BGxHOFS/VOFS (in VBlank)
};
void AnimateTiles(TileAnimation* animation);  // 0x08061a24
void AnimateMapObjects(TileMap* map);         // 0x08063120

// The display state object at 0x02000000 (0x50 bytes).
struct Display {
    u8 unknown_00[4];
    u32 mode;                    // +0x04 resource id of the map set
    u32 level;                   // +0x08 (-1 when nothing is loaded)
    TileMap map;                 // +0x0c; layers at +0x38
    u8 loaded;                   // +0x48
    u8 unknown_49[3];
    const void* refreshVtable;   // +0x4c vtable 0x02005d9c, slot 0 = Redraw

    TileMap* Map() { return loaded ? &map : nullptr; }
    BackgroundLayer* Layer(u32 i) { return map.layers[i]; }
    // Priority bits of a layer's control register (state +0xc), if it exists.
    static u8 Priority(const BackgroundLayer* bg);
    // 0x0805cc04: collision attribute of the map tile at a 24.8 position.
    u8 TileAttribute(Fixed x, Fixed y);
    u8 TileAttribute(const Entity::Position& p) { return TileAttribute(p.x, p.y); }
    // 0x0805cc68, slot 0 of the part at +0x4c: redraw the map and the layers
    // (called once a frame and after the player respawns).
    void RespawnRefresh();
    void ScrollBy(const Entity::Position& step);  // 0x0805cb3c: the layers that follow the camera
    Entity::Position ScrollStep() const;          // 0x0805cb04: the last step given to ScrollBy
    // 0x0805c9c8: draw a level's map with the view's top-left at (left, top).
    void LoadMap(u32 mode, u32 level, s32 left, s32 top, bool redraw);
    void UnloadMap();                              // 0x0805cab8
    void SetScroll(Entity::Position* topLeft);    // 0x0805cc20 (may clamp it)
    // 0x0805cbb4: a position on the map converted to a layer's own
    // coordinates (0x08061f7e / 0x08061f8c: the layer's parallax).
    void ToLayerPosition(u8 layer, Entity::Position* p);
};
extern Display* gDisplay;

// The interface a level map offers for its attribute table (vtable 0x02005dac:
// both queries return 0). The byte at +0 is set to 1 by every constructor.
class MapAttributeSource {
 public:
    struct Record { u16 v[4]; u8 kind; };
    MapAttributeSource() : unknown_0_(1) {}
    virtual bool GetRecord(u32 i, Record* out) { return false; }  // 0x0805ce10
    virtual u16 RecordCount() { return 0; }                        // 0x0805ce14
    virtual void Slot2() {}                                        // 0x0805cf9c
    virtual ~MapAttributeSource() {}                               // 0x0805cfa8
 protected:
    u8 unknown_0_;
};

// A level's map (vtable 0x02005d4c): loads it into the display and keeps a
// copy of its attribute table and a table of its placed objects.
class LevelMap : public MapAttributeSource {
 public:
    // A placed object of the map: the table, the object's 8-byte record and
    // its index.
    struct Placed { const u8* table; const u8* record; u32 index; };

    LevelMap(u32 mode, u32 level, s32 left, s32 top);  // 0x0805ba08
    ~LevelMap() override;                              // 0x0805bc20
    bool GetRecord(u32 i, Record* out) override;       // 0x0805b9dc
    u16 RecordCount() override;                        // 0x0805bd5c

    Placed* FindPlaced(s32 x, s32 y);                  // 0x0805bc68
    Placed* PlacedAt(u32 i) { return &placed_[i]; }    // 0x0805bd50
    s32 PlacedCount() const { return placedCount_; }   // 0x0805bdc8
    const u32* Attributes() const { return attributes_; }  // 0x0805bd74
    BackgroundLayer* Layer(u32 i) { return display_->Layer(i); }  // 0x0805bd78
    BackgroundLayer* OwnLayer() { return display_->Layer(layer_); }  // 0x0805bd84
    void RefreshLayers();                              // 0x0805bd94
    u8 LayerFlags(u8 i) const { return layerFlags_[i]; }  // 0x0805bdbc
    TileMap* Map() { return display_->Map(); }         // 0x0805bdcc / 0x0805bde8
    u32 Level() const { return level_; }               // 0x0805be04
    u8 LayerCount() const { return header_[0]; }       // 0x0805be08
    u8 layer() const { return layer_; }                // 0x0805be10
    void set_layer(u8 l) { layer_ = l; }               // 0x0805be14
    Display* display() { return display_; }            // 0x0805be18 / 0x0805be1c
    u8 TileAttribute(const Entity::Position& p) { return display_->TileAttribute(p); }  // 0x0805c888

    // Collision helpers (none of them is called by the game).
    void ClipMove(const Entity::Position& pos, Entity::Position* delta);  // 0x0805be5c
    u32 TileFlags(const Entity::Position& p, const u32* table);           // 0x0805c0e8
    void ClampAxes(const Entity::Position& pos, Entity::Position* delta,
                   u32 axes, const Entity::Position& limit);               // 0x0805c12c
    void SnapAxis(const Fixed* pos, Fixed* delta, const Fixed* limit);     // 0x0805c164
    u8 CellDistance(const Fixed* a, const Fixed* b);                       // 0x0805c1e8
    s32 AxisOrder(u32* out, const Entity::Position& pos, const Entity::Position& delta);  // 0x0805c20c
    struct Probe { s32 x, y; u8 bottom; };
    u32 ProbeBox(const Entity::Position& pos, s32 w, s32 h, const u32* table, bool outline);  // 0x0805c2a4
    u32 ProbeFlags(const Probe* points, s32 n, const u32* table);          // 0x0805c594
    u32 ResolveBoxes(Entity::Position* delta, const s16 box[4], const s16 obstacle[4], bool noSnap);  // 0x0805c668

 protected:
    u8 layer_;               // +0x08
    u8 layerFlags_[4];       // +0x09 byte 0x1c of each layer header, & 3
    u32 level_;              // +0x10
    const u8* resource_;     // +0x14
    const u8* resource2_;    // +0x18 same
    const u8* header_;       // +0x1c the level's header in the resource
    u32* attributes_;        // +0x20 tracked copy: u32 size, then the table
    s32 placedCount_;        // +0x24
    Placed* placed_;         // +0x28
    Display* display_;       // +0x2c
};


}  // namespace game
