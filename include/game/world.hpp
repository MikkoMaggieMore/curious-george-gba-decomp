// Game-level globals and services the hand-converted classes call: the level
// table, the session, music, the save-backed game variables and the level object.
// Names are inferred from use; ROM addresses are noted.
#pragma once
#include "game/engine.hpp"

namespace game {

// One entry per level (23), at 0x0806abf8. Purpose of the fields is partly guessed.
struct LevelInfo {
    u8  flag0;        // tested by RespawnPosition and LevelCompleteAction; 0 for every level
    u8  resourceId;   // 0x1f.. 0x35, one per level (0x08005768 reads it)
    u16 unknown_2;
    u32 timeLimit;    // seconds, for the timed levels (0x08005798 reads it)
};
extern const LevelInfo kLevelInfo[23];

// Told about the play screen's outcomes (the play screen's list holds the
// session; the session's list holds the game mode).
class PlayScreenListener {
 public:
    virtual void OnLevelEvent() = 0;  // slot 0: player event 7, pause menu event 7
    virtual void OnDemoEnded() = 0;   // slot 1: a demo's recorded input ran out, pause menu event 4
    virtual void OnGameOver() = 0;    // slot 2: out of lives (player event 5), pause menu event 6
};

class PlayScreen;

// The session object at 0x0300201c (0x18 bytes, vtable 0x020004cc): runs one
// level at a time on a play screen, and passes the screen's outcomes on to
// its own listeners. Hand-converted in src/game/game_session.cpp.
class GameSession : public PlayScreenListener {
 public:
    static void Create();   // 0x08005004
    static void Destroy();  // 0x08005020
    GameSession();          // 0x08004fb8
    virtual ~GameSession(); // slot 3 0x08004fdc
    void OnLevelEvent() override;  // 0x08005160
    void OnDemoEnded() override;   // 0x0800535c
    void OnGameOver() override;    // 0x08005558

    void StartLevel(u8 level);                    // 0x08005048
    void StartDemo(u8 level, u32 recording);      // 0x08005058
    void EndLevel(bool clearScore);               // 0x08005108
    void AddListener(PlayScreenListener* l) { ListAdd(&listeners_, l); }
    void RemoveListener(PlayScreenListener* l) { ListRemove(&listeners_, l); }

    static u32 LevelCount() { return 23; }        // 0x08005754
    static bool Unused08005140() { return false; } // 0x08005140
    u8 levelNumber() const { return u8(level + 1); }              // 0x08005144
    u32 TimeLimit() const { return kLevelInfo[level].timeLimit; }  // 0x08005798

    PlayScreen* screen = nullptr;  // +0x10
    u8 level = 0xff;               // +0x14 index into kLevelInfo
 private:
    void Begin(u8 level);                       // 0x08005074
    void OpenScreen(const LevelInfo& info, u8 level);  // 0x080057ac
    void CloseScreen(bool clearScore);          // 0x080057e0
    ObjectList listeners_;  // +0x00
};
inline u8 LevelResource(u8 level) { return kLevelInfo[level].resourceId; }  // 0x08005768
extern GameSession* gSession;

// What the camera looks at (made by 0x0800c7c8 for an entity: it keeps a
// weak link to it). Slot 1 writes the point to look at into the camera.
class CameraTarget {
 public:
    virtual ~CameraTarget() {}                  // slot 0
    virtual void Aim(struct Camera* cam) = 0;   // slot 1
};
CameraTarget* MakeEntityCameraTarget(Entity* e);  // 0x0800c7c8 (0x10 bytes)
// A target that nudges the camera by a fixed offset (vtable 0x083dc984).
class CameraOffsetTarget : public CameraTarget {
 public:
    void Aim(struct Camera* cam) override;  // 0x080011fc
    Fixed dx = 0, dy = 0;                   // +0x04
};

// The level's bounds in pixels (0x0300202c..0x03002032), and the camera's
// limits derived from them: the view is 240 x 160, so the centre stays 120
// and 80 pixels inside (one pixel more on the right and bottom).
extern u16 gLevelLeft, gLevelTop, gLevelRight, gLevelBottom;

// The camera (0x03002008, 0x28 bytes): the centre of the view, and how far it
// moved this frame (UILayerScroll adds it to a layer's scroll speed).
struct Camera {
    Camera();     // 0x080009e4
    ~Camera() { SetTarget(nullptr); }
    static void Create();   // 0x08001258
    static void Destroy();  // 0x08001274
    // 0x080007d0: centred on (x, y), scrolling background layer `layer`.
    void Init(u32 layer, Fixed x, Fixed y);
    void Update();          // 0x0800081c: follow the target, shake, scroll
    void ReleaseTarget();   // 0x080007f8
    void SetTarget(CameraTarget* t);  // 0x080009b8 (deletes the old one)
    // 0x080012b8: make the camera follow an entity.
    void Follow(Entity* e) { SetTarget(MakeEntityCameraTarget(e)); }
    // 0x08000aa4: jump to a point at once and redraw the screen there.
    void SnapTo(const Entity::Position& p);
    void ClampToLevel(Entity::Position* p) const;  // 0x08000a00

    Fixed x = 0, y = 0;        // +0x00
    u32 layer = 0;             // +0x08 the background layer it scrolls
    CameraTarget* target = nullptr;  // +0x0c
    Fixed shake = 0;           // +0x10 shake amount (0x800 when NPCs stamp right next to the player)
    Fixed dx = 0, dy = 0;      // +0x14
    u8 frozen = 0;             // +0x1c 1: Update does nothing
    u32 shakeFrames = 0;       // +0x20
    u8 clampX = 1, clampY = 1; // +0x24 keep the view inside the level
};
extern Camera* gCamera;
void EmptyStub080009b4();  // 0x080009b4: called before the camera is saved for a sub-screen
inline bool CurrentLevelFlag0() { return kLevelInfo[gSession->level].flag0 != 0; }  // 0x08005150

// Music (0x0800b64c / 0x0800b66c wrap the sound driver at 0x02000760).
void PlaySong(u32 song);
void StopSong();

// KillListener: see engine.hpp.

// One entry of a level class table: what the level loader does with the
// placed objects whose class string matches name (case-insensitive).
struct PlacedClassEntry {
    const char* name;
    u32 (*stateSize)();          // bytes of state kept for each object across unloads (or null)
    void (*load)(const PlacedObjectDef* def, void* state);  // called once with the level data (or null)
    CreateFn create;             // makes the object (null: it is only loaded)
};
// 0x080033cc: the side-scrolling levels' table (0x0806a828: StartPosition,
// RespawnPosition, Waypoint, the UI classes, the creatures...; ends with a null name).
const PlacedClassEntry* SideScrollingClassTable();

// The level data reader at 0x020004f4 (8 bytes; src/engine/level_data.cpp):
// the resource it reads is at +4. Offsets inside the resource: +0x14 and
// +0x1c block tables, +0x20 level count, +0x24 levels (12 bytes: main group,
// unknown, group table), +0x28 class string count, +0x2c class strings
// (each: id, then the name).
struct LevelData {
    LevelData() : data(nullptr) {}                // 0x080612f8
    ~LevelData() {}                               // 0x08061300
    void SelectBank(u32 resource);                // 0x08061318
    void Clear() { data = nullptr; }              // 0x0806132c
    u32  Field10() const;                         // 0x08061334
    const u8* Block14(u32 i) const;               // 0x0806133c
    u32  Field18() const;                         // 0x0806134c
    const u8* Block(u32 i) const;                 // 0x08061354 (pickup templates)
    u32  LevelCount() const;                      // 0x08061364
    u32  LevelField4(u32 level) const;            // 0x0806136c
    u16  Load(u32 level);                         // 0x08061380: returns its main group id
    u32  GroupSize(u32 level, u16 group);         // 0x08061394: placed objects in a group
    const PlacedObjectDef* Item(u32 i, u32 level, u16 group);  // 0x080613b4
    s32  ClassStringCount();                      // 0x080613e0
    const char* ClassString(s32 i);               // 0x080613e8
    const char* ClassStringName(u32 classString); // 0x080613f8
    s32  ClassStringId(s32 i);                    // 0x08061400
    const u32* TargetIds(const TargetList* list); // 0x08061418: a target list's object indices

    u32 unknown_0;
    const u8* data;  // +4
};
extern LevelData* gLevelData;

// Where a generated object goes: objects at `from` are created shifted to `to`
// on the axes that are set (POG_GenerateBox moves a box onto the view).
struct PogOffset {
    s32 fromX, fromY;  // +0x00 pixels
    s32 toX, toY;      // +0x08
    u8  applyX, applyY;  // +0x10
};

// The level object at 0x03002024 (0x2a58 bytes, made by 0x080073e0). It
// holds two groups of placed objects (0: the level, 1: a second set loaded
// on top, e.g. by StructureEvent), spawns them from the level data and
// "streams" them: objects whose cell (64 x 64 pixels) scrolls into a window
// around the view are created, and ones that leave it are removed, their
// state kept in a per-object record. Each object it makes has the level in
// its child list, so it is told when the object goes.
class Level : public KillListener {
 public:
    static void Create();   // 0x080073e0
    static void Destroy();  // 0x08007400
    Level();                // 0x08007428
    ~Level() override;      // 0x08007484
    void OnKilled(Entity* entity) override;  // 0x080088c0

    // 0x080074e0: start using a class table; the window is cellsX x cellsY cells.
    void Begin(const PlacedClassEntry* classes, s32 cellsX, s32 cellsY);
    void End();  // 0x0800776c: remove both groups
    // 0x08007548: replace slot's objects by a group of the level data (group
    // 0xffff: load the level and use its main group). Objects of a streamed
    // group come and go with the view.
    void LoadGroup(u32 level, u16 group, u16 slot, bool streamed);
    // 0x080075b8: make the group's objects: all of them, or (streamed groups)
    // the ones marked to start and the ones around the view.
    void SpawnGroup(u16 slot);
    void DetachGroup(u16 slot);  // 0x08007660: kill its objects and forget it

    void GeneratePogs(s32 centerX, s32 centerY, s32 width, s32 height,
                      const PogOffset* offset = nullptr);  // 0x080077b0
    // 0x080078b0: GeneratePogs over the window around the centre of the view.
    void RegeneratePogsAtView();
    // 0x080076fc: once the view moved, remove what left the window (0x08008200)
    // and create what entered it (0x08008434).
    void StreamObjects();
    Entity* FindEntity(u32 index, u16 slot);                  // 0x080087c0
    // 0x080087e0: the object a record made; if there is none and the record
    // allows it (or reset is set: reload it from the level data first), make it.
    Entity* FindOrSpawn(u32 index, u16 slot, bool* existed, bool reset);
    const PlacedObjectDef* FindDef(u32 index, u16 slot) const; // 0x080088a4: an entity's level-data record
    // 0x08025ae0 and its copies: the index-th entity of a target list, if it is a T.
    template <class T> T* FindTarget(const TargetList* list, u16 link, u32 index = 0);

    bool begun() const { return begun_ != 0; }
    // Whether a group is loaded, and whether it streams (the play screen
    // stops group 0 while a sub-screen is shown).
    bool GroupLoaded(u16 slot) const { return groups_[slot].Loaded(); }
    void SetGroupSpawned(u16 slot, bool on) {
        if (on) groups_[slot].SetSpawned(); else groups_[slot].ClearSpawned();
    }
    s32 viewLayer() const { return viewLayer_; }
    void setViewLayer(s32 l) { viewLayer_ = l; }

 private:
    // What the level keeps for each placed object (0x18 bytes).
    struct Record {
        enum : u8 {
            kStreamed = 1 << 0,  // comes back when its cell scrolls into view (level data +0x10)
            kOnDemand = 1 << 1,  // FindOrSpawn may make it (level data +0x11)
            kGone     = 1 << 2,  // destroyed for good
            kBit3     = 1 << 3,
            kSaved    = 1 << 4,  // its state was saved when it went
        };
        u32 classIndex;               // +0x00 entry in the class table
        u16 x, y;                     // +0x04 pixels (where it was last)
        const PlacedObjectDef* def;   // +0x08
        void* state;                  // +0x0c
        Entity* entity;               // +0x10 while it exists
        bool Exists() const { return entity != nullptr; }  // 0x080698a4
        u8 flags;                     // +0x14
        u8 pad[3];
        void Init(u32 cls, const PlacedObjectDef* d, void* s);  // 0x08008a3c
    };
    struct Group {
        Record* records = nullptr;  // +0x00
        u32 count = 0;              // +0x04
        s32 level = -1;             // +0x08 level data it came from
        u32 groupId;                // +0x0c
        u8 spawned = 0;             // +0x10
        u8 streamed = 1;            // +0x11
        bool Loaded() const { return records && level != -1; }  // 0x08069830
        void ClearSpawned() { spawned = 0; }                     // 0x08069820
        void SetSpawned() { spawned = 1; }                       // 0x08069828
        u32 Count() const { return count; }                      // 0x080698d0
        s32 Source() const { return level; }                     // 0x080698cc
        u32 Id() const { return groupId; }                       // 0x080698c8
    };
    // The grid of records waiting to be streamed in: 256 buckets by cell, and
    // 512 nodes {u16 group | index << 4, u16 next}.
    struct Grid {
        struct Node { u16 key; u16 next; };
        Node nodes[0x200];   // +0x000
        u16 free;            // +0x800
        u16 buckets[0x100];  // +0x802
        void Init();         // 0x08008a84
        static u32 Bucket(s32 cellX, s32 cellY) { return u32(cellX ^ (cellY << 2)) & 0xff; }
    };
    static constexpr u32 kArenaSize = 0x2000;

    Record& record(u16 slot, u32 index) { return groups_[slot].records[index]; }
    void ResetArena() { arenaUsed_ = 0; }  // 0x08007a04
    void* AllocState(u32 size);            // 0x08007a14
    // 0x08007a40: set up record i from the level data.
    void LoadRecord(Record* r, u16 slot, u32 i, u32 level, u16 group, const u16* classMap);
    void MapClassStrings(u16* classMap);   // 0x08007b48: class string -> table index
    void LoadRecords(Group* g, u16 slot, u32 level, bool streamed, u16 group);  // 0x08007c84
    void AddToGrid(Record* r, u16 slot, u32 index);       // 0x08007e30
    void RemoveFromGrid(u32 index, Record* r, u16 slot);  // 0x08007eac
    void SpawnCell(s32 cellX, s32 cellY, const PogOffset* offset);  // 0x08007f8c
    bool Spawn(u32 index, u16 slot, const PogOffset* offset);       // 0x080080b8
    void SpawnStarting(u16 slot);  // 0x08007930
    void SpawnAll(u16 slot);       // 0x080079cc
    void UnloadOutsideWindow();    // 0x08008200
    void LoadEnteredCells();       // 0x08008434
    Entity::Position ViewCentre() const;

    Group groups_[2];               // +0x08
    Grid grid_;                     // +0x30
    alignas(4) u8 arena_[kArenaSize];  // +0xa34 object state (read as words)
    u32 arenaUsed_;                 // +0x2a34
    s32 viewLayer_;                 // +0x2a38 background layer the view follows
    const PlacedClassEntry* classes_;  // +0x2a3c
    s32 lastX_, lastY_;             // +0x2a40 view centre at the last StreamObjects, pixels
    u8 begun_ = 0;                  // +0x2a48
    u8 started_ = 0;                // +0x2a49
    s32 cellsX_ = -1, cellsY_ = -1; // +0x2a4c window size in cells
    s32 levelId_ = -1;              // +0x2a54
};
extern Level* gLevel;

// The running game mode (front end, world map...) registers its command
// interface (a secondary base at +0x24) in the list at 0x03002074 (created by
// 0x080133e4). StructureEvent sends it commands; names are inferred, the
// numbers are StructureEvent's.
class GameMode {
 public:
    // Every slot defaults to doing nothing (0x08069974 down to 0x0806994c).
    virtual void Command0(u16 arg) { (void)arg; }   // slot 0 0x08069974
    virtual void Command18(u32 arg) { (void)arg; }  // slot 1 0x08069970
    virtual void StartLevel() {}        // slot 2 0x0806996c: commands 1 and 25 (after choosing the level)
    virtual void OpenPauseMenu() {}     // slot 3 0x08069968: command 6, and Start on the world map
    virtual void Command7() {}          // slot 4 0x08069964
    virtual void Command8() {}          // slot 5 0x08069960
    virtual void Command24() {}         // slot 6 0x0806995c
    // slot 7 (not used by StructureEvent): the menu sets a layer's auto-scroll.
    virtual void ScrollLayer(u8 layer, Fixed vx, Fixed vy) { (void)layer; (void)vx; (void)vy; }  // 0x08069958
    virtual void Command20() {}         // slot 8 0x08069954 (the credits: leave them)
    virtual void Command23() {}         // slot 9 0x08069950
    virtual void Command22() {}         // slot 10 0x0806994c
};
void CreateGameModeList();   // 0x080133e4: gGameModes
void DestroyGameModeList();  // 0x08013400
extern ObjectList* gGameModes;  // 0x03002074

// The game flow (0x030020c0) is in game/game_flow.hpp.

// Resolves a target list to entity ids (0x08061418 on the table at 0x020004f4).
const u32* ResolveTargetIds(const TargetList* list);
// 0x08061354 on the same table: a block of level data by id (pickup templates).
const void* FindLevelData(u32 id);
// Where the level starts (0x03002034..0x03002041): reset by 0x0800a798 and
// filled in from the level's StartPosition object (0x0800a7f8, its class
// table load function). The player reads the point as its respawn point.
struct LevelStart {
    u16 unknown_0;   // 0x03002034
    u16 x, y;        // 0x03002036 pixels
    u16 layer;       // 0x0300203a background layer the view follows
    u8  found;       // 0x0300203c a StartPosition was loaded
    u8  value16;     // 0x0300203d level data +0x16
    u8  value14;     // 0x0300203e level data +0x14
    u8  keepValue15; // 0x0300203f set by the pause menu's restart
    u8  flag17;      // 0x03002040 level data +0x17 (1 on reset; checkpoints set it)
    u8  value15;     // 0x03002041 level data +0x15, taken only while keepValue15
};
extern LevelStart gLevelStart;
void ResetLevelStart();                                   // 0x0800a798
void LoadStartPosition(const PlacedObjectDef* def, void*);  // 0x0800a7f8
void KeepStartValue15();                                  // 0x0800a78c
inline u16 RespawnPixelX() { return gLevelStart.x; }      // 0x0800a860
inline u16 RespawnPixelY() { return gLevelStart.y; }      // 0x0800a86c
inline void SetRespawnPixelX(u16 v) { gLevelStart.x = v; }  // 0x0800a878
inline void SetRespawnPixelY(u16 v) { gLevelStart.y = v; }  // 0x0800a884
inline void SetStartValue16(u8 v) { gLevelStart.value16 = v; }  // 0x0800a890
inline u16 StartLayer() { return gLevelStart.layer; }     // 0x0800a8a8
inline u8 StartValue16() { return gLevelStart.value16; }  // 0x0800a8b4
inline u8 StartValue14() { return gLevelStart.value14; }  // 0x0800a8c0
inline u8 LevelStartFlag() { return gLevelStart.flag17; } // 0x0800a8cc
// 0x0800a6e4: forget the level's bounds; 0x0800a740: set the ones still unset.
void ResetLevelBounds();
void SetLevelBoundsIfUnset(u16 left, u16 top, u16 right, u16 bottom);
// 0x080045c0 on the object at (*0x02000000)+8: a level transition is under
// way (inferred; the player cannot be hurt then).
bool LevelTransitionActive();

template <class T> T* Level::FindTarget(const TargetList* list, u16 link, u32 index) {
    if (list->count == 0 || index >= list->count) return nullptr;
    Entity* e = FindEntity(ResolveTargetIds(list)[index], link);
    return e ? static_cast<T*>(e->Cast(T::GetTypeId())) : nullptr;
}

// Objects that keep state outside the level register here (0x03002010):
// LogicSwitch, UI objects and the password watcher. The registry collects each
// one's SaveState() (slot 24).
class PersistentObjects {
 public:
    static void Create();        // 0x08002084
    static void Destroy();       // 0x080020bc
    void Register(Entity* e) { objects_[count_++] = e; }  // 0x080020dc
    void Unregister(Entity* e);  // 0x08002120
    void KillAll();              // 0x08002164

 private:
    Entity* objects_[0x200] = {};  // +0x000
    s32 count_ = 0;                // +0x800
};
extern PersistentObjects* gPersistentObjects;

// The save data (0xd4 bytes), created on first use at 0x0300200c (ctor 0x080012d8).
// A countdown in minutes, seconds and frames (4 bytes; 0x080696d8 sets one
// from a frame count).
struct Clock {
    u16 minutes;
    u8  seconds;
    u8  frames;
    void Set(u32 total);  // 0x080696d8 (total / 3600, then / 60, then the rest)
    u32 TotalSeconds() const { return minutes * 60u + seconds; }
};

// What the level-end tally shows (0x08001b10).
enum TallyValue : u8 {
    kTallyNone, kTallyTimeLimit, kTallyTimeLeft, kTallyTimePoints, kTallyBananas,
    kTallyBananaPoints, kTallyScore, kTallyLevelTotal, kTallyBonus, kTallyGrandTotal,
};

class SaveData {
 public:
    SaveData();
    void NewGame();                       // 0x08001368
    void set_fieldCC(u32 v) { *reinterpret_cast<u32*>(&raw_[0xcc]) = v; }  // 0x08001360
    // 0x080013c8: forget the level's bananas and points unless a checkpoint
    // was reached.
    void ResetLevelProgress();
    void TickClock();                     // 0x080013e8: one frame off the countdown
    u32 Tally(u8 what) const;             // 0x08001b10
    void MuteMusic();                     // 0x08001c14
    void RestoreMusic();                  // 0x08001c34
    // 0x08001c54: the record a fresh stored save would hold (0x6c bytes).
    void MakeDefaultRecord(u8* out) const;
    u32 FinishedMask() const;             // 0x080016a0: bit n: level n finished
    bool MarkFinished(u32 mask);          // 0x080016cc: false if one is not yet played
    u32 OpenLevel() const;                // 0x08001708: the level that is open (14: none)
    bool PasswordValid(u32 packed) const; // 0x080018d8
    static u16 Checksum(u32 packed);      // 0x08001a94
    u32 MakePassword() const;  // 0x08001768: lives, progress and so on packed into 8 nibbles
    // 0x0800198c: decode a password into the save; false if it is not valid.
    bool LoadPassword(u32 password);
    void SetProgress(u32 levels);          // 0x08001504: mark levels done / current / locked
    void set_lives(u8 lives) { raw_[0] = lives; }
    // World map. Each of the 14 levels has a state byte at +0xb4: 0 locked,
    // 1 open, 2 and up played (4 and up counts as finished).
    u8 currentLevel() const { return raw_[1]; }
    void SetCurrentLevel(u8 level) { if (raw_[1] != level) raw_[1] = level; }  // 0x08001350
    u8 LevelState(u32 level) const { return raw_[0xb4 + level]; }              // 0x080014fc
    // 0x080014b8: raise a level's state (never lower it); opens the next level
    // if it was locked. False if the state was already that high.
    bool RaiseLevelState(u32 level, u8 state) {
        if (state <= LevelState(level)) return false;
        u32 next = level + 1;
        if (LevelState(next) == 0 && next <= 13) raw_[0xb4 + next] = 1;
        raw_[0xb4 + level] = state;
        return true;
    }
    u32 FinishedLevels() const {  // 0x08001638
        u32 n = 0;
        for (u32 i = 0; i < 14; ++i) if (LevelState(i) > 3) ++n;
        return n;
    }
    // Set when a level is left back to the map (the map then reveals the path).
    // Save storage is stubbed out in this build (passwords are used instead):
    bool LoadFromStorage() { return true; }    // 0x08001b00
    bool HasStoredSave() { return false; }     // 0x08001b04
    bool WriteToStorage() { return false; }    // 0x08001b08
    void set_flagAB(bool v) { raw_[0xab] = v; }        // meaning not recovered
    void set_field8C(u32 v) { *reinterpret_cast<u32*>(&raw_[0x8c]) = v; }
    void ToggleFlagA7() { raw_[0xa7] ^= 1; }           // an option (inferred)
    void ToggleFlagA8() { raw_[0xa8] ^= 1; }           // an option (inferred)
    bool noDamage() const { return raw_[0xa8] != 0; }  // hits take no hit points (a cheat; inferred)
    // Set to skip the in-level dialogue (inferred from PlacedSpeechBubble).
    bool skipSpeech() const { return raw_[0xac] != 0; }
    // +0xb0: the language chosen on the language screen (0-4).
    void set_language(u32 l) { *reinterpret_cast<u32*>(&raw_[0xb0]) = l; }
    bool levelJustFinished() const { return raw_[0xae] != 0; }
    void set_levelJustFinished() { raw_[0xae] = 1; }
    // +0xad: after the credits the flow goes to the world map either way
    // (meaning not recovered).
    bool flagAD() const { return raw_[0xad] != 0; }
    void set_skipSpeech(bool v) { raw_[0xac] = v; }  // set while a demo plays
    void clear_levelJustFinished() { raw_[0xae] = 0; }
    u8 difficulty() const { return raw_[0x0b]; }  // indexes 0x0806ada0 (inferred)
    u8 field09() const { return raw_[0x09]; }  // picks the health gauge's sprite (table 0x0806c640)
    u8 field90() const { return raw_[0x90]; }  // HUD mode: 3 and 4 change what gauges show
    // 0x080013b4: a checkpoint was reached in this level (0x080013c8 keeps the
    // level's progress while this is set; inferred).
    void MarkCheckpoint() { if (raw_[0x91] == 0) raw_[0x91] = 1; }
    void ClearCheckpoint() { raw_[0x91] = 0; }
    // Pickups.
    u8 lives() const { return raw_[0]; }
    bool infiniteLives() const { return raw_[0xa6] != 0; }  // (inferred: a cheat)
    void set_infiniteLives(bool v) { raw_[0xa6] = v; }      // 0x080696c4
    void set_noDamage(bool v) { raw_[0xa8] = v; }           // 0x080696bc
    void set_flagA9() { raw_[0xa9] = 1; }                   // 0x080696b4 (meaning not recovered)
    s32 score() const { return *reinterpret_cast<const s32*>(&raw_[0x88]); }  // +0x88
    void set_score(u32 v) { *reinterpret_cast<u32*>(&raw_[0x88]) = v > 999999 ? 999999 : v; }
    void set_field90(u8 mode) { raw_[0x90] = mode; }
    // On respawn the score and the word at +4 are cleared.
    void ClearForRespawn() {
        *reinterpret_cast<u32*>(&raw_[0x88]) = 0;
        *reinterpret_cast<u32*>(&raw_[0x04]) = 0;
    }
    // The countdown runs (TickClock does nothing otherwise). Level ends stop
    // it, and pickups of kinds 6 and 8 stop it while they show.
    bool clockRunning() const { return raw_[0x84] != 0; }
    void set_clockRunning(bool v) { raw_[0x84] = v; }
    u8 bananas() const { return raw_[0x85]; }  // this level's (x1000 in the tally)
    // The word at +4: bonus points (the tally adds them last).
    u32 bonus() const { return *reinterpret_cast<const u32*>(&raw_[0x04]); }
    void set_bonus(u32 v) { *reinterpret_cast<u32*>(&raw_[0x04]) = v; }
    u8 field08() const { return raw_[0x08]; }
    void set_field08(u8 v) { raw_[0x08] = v; }
    bool flagAB() const { return raw_[0xab] != 0; }
    // 0x08001f98: in HUD modes 3 and 4, (re)start the countdown at +0x7c from
    // the level's time; otherwise clear it.
    void StartTimer();
    // The countdown of timed levels (+0x7c), and the time it started from
    // (+0x80).
    Clock& clock() { return *reinterpret_cast<Clock*>(&raw_[0x7c]); }
    const Clock& clock() const { return *reinterpret_cast<const Clock*>(&raw_[0x7c]); }
    Clock& startClock() { return *reinterpret_cast<Clock*>(&raw_[0x80]); }
    u16 timerMinutes() const { return clock().minutes; }
    u8 timerSeconds() const { return clock().seconds; }
    // A cheat: the player cannot be hurt and can fly with L (inferred).
    bool invulnerable() const { return raw_[0xa5] != 0; }
 private:
    alignas(4) u8 raw_[0xd4];
};
extern SaveData* gSaveData;  // 0x0300200c
// The accessor every caller inlines: made on first use (operator new, 0xd4).
inline SaveData* Save() {
    if (!gSaveData) gSaveData = new SaveData;
    return gSaveData;
}
inline void DestroySave() {  // at the end of AgbMain
    delete gSaveData;
    gSaveData = nullptr;
}

// Times the frames (0x0c bytes at 0x030020c4); the main loop's last handler
// waits out the rest of each frame (see boot.cpp).
struct FramePacer {
    static void Create();   // 0x0801e49c
    static void Destroy();  // 0x0801e4b8
    u32 frameStart = 0;     // FrameCounter() when the frame began (not set by the constructor)
    u32 frameLength = 1;    // 0x0801e478: in VBlanks
    u8  overran = 0;        // +0x08 the last frame took too long
};
extern FramePacer* gFramePacer;
inline void SetLevelStartFlag(u8 v) { gLevelStart.flag17 = v; }  // 0x0800a8fc

// The keypad (0x10c bytes, vtable 0x02005c7c; src/engine/keypad.cpp): reads
// the buttons into `local`, or plays a recording back into it, or records
// it, or, in a link-cable game, keeps both GBAs' keys in step.
class KeypadLinkListener;
struct KeyRecorder;
class Keypad : public EngineListObject {
 public:
    enum Mode : u32 {
        kOff = 0,
        kLinkWaiting = 1,  // only kLinked can follow
        kLive = 2,
        kLinked = 3,
        kPlayback = 4,     // goes back to kLive by itself at the end
        kRecording = 5,    // goes back to kLive after 0x708 frames
    };

    Keypad();                  // 0x08058948
    ~Keypad() override;        // 0x08069f5c
    void Pause() override {}   // 0x08058940: the keypad is never paused
    void Resume() override {}  // 0x08058944
    void Update() override;    // 0x08053b9c
    void Poll() { Update(); }  // (the game calls the update directly too)
    void SetMode(u32 mode);    // 0x080546b0

    // Small accessors nothing calls (0x0805b27c..0x0805b2dc).
    bool Desynced() const { return desync_; }            // 0x0805b27c
    void SetDesynced(u8 v) { desync_ = v; }              // 0x0805b288
    u32  RemoteTag() const { return remoteTag_; }        // 0x0805b294
    void SetLocalTag(u8 v) { localTag_ = v & 0xf; }      // 0x0805b2a0
    void SetIgnored(u16 keys) { ignored = keys; }        // 0x0805b2b8
    void SetAbortKeys(u16 keys) { abortKeys_ = keys; }   // 0x0805b2c0
    u32  GetMode() const { return mode; }                // 0x0805b2c8
    void SetRecording(const void* r) { recording = r; }  // 0x0805b2cc
    KeyChannel* Remote() { return &remote_; }            // 0x0805b2d0
    KeyChannel* Local() { return &local; }               // 0x0805b2d4

 private:
    void ReadButtons();     // 0x08054014
    void UpdateLinked();    // 0x08058ab0
    void ReceiveLinked();   // 0x08059e40
    void ClearChannels(u32 count);

 public:
    ObjectList linkListeners;  // +0x1c KeypadLinkListener objects
    KeyChannel local;          // +0x24 the keys the game reads
    u32 mode = kLive;          // +0x54
    u32 unknown_58 = 2;        // +0x58
    u16 ignored = 0;           // +0x5c keys ignored until they are let go
    KeyRecorder* recorder = nullptr;        // +0x60 while playing or recording
    const void* recording = nullptr;         // +0x64 what kPlayback plays
 private:
    u16 abortKeys_ = 0x3ff;    // +0x68 any of these stops a playback
    u8  linkStarted_ = 0;      // +0x6c
    KeyChannel remote_;        // +0x70 the other GBA's keys
    KeyChannel sent_;          // +0xa0 our keys sent this frame
    KeyChannel saved_;         // +0xd0 `local` while the new keys are read
    u8  localTag_ = 0;         // +0x100 low nibble, sent in every packet
    u32 remoteTag_ = 0;        // +0x104 low nibble, the other GBA's tag
    u8  desync_ = 0;           // +0x108 the two GBAs disagree
    u8  frame_ = 0;            // +0x109 low nibble: frame number mod 13
    u8  session_ = 0;          // +0x10a low 2 bits: counts 0, 1, 2 per link start
};
// Told about the link: slot 0 after 50000 polls without a packet, slot 1
// when it gives up (420000), slot 2 each time the other GBA's keys arrive.
class KeypadLinkListener {
 public:
    virtual void OnLinkSlow() = 0;
    virtual void OnLinkLost() = 0;
    virtual void OnLinkReceived() = 0;
 protected:
    u8 node_[4];
};
// Told when a playback ends (slot 2), on the list made by 0x0806183c.
class DemoListener {
 public:
    virtual void Slot0() {}
    virtual void Slot1() {}
    virtual void OnPlaybackEnded() = 0;
 protected:
    u8 node_[4];
};
ObjectList* DemoListeners();  // 0x0806183c (0x03001340)
void CreateKeypad();          // 0x08058a64 (0x03002124)
void DestroyKeypad();         // 0x08058a88, never called
// An object told about key changes (UIKeypadObserver is one). The argument
// points at the key mask.
class KeypadListener {
 public:
    virtual void OnHeld(const u16* keys) = 0;      // slot 0
    virtual void OnPressed(const u16* keys) = 0;   // slot 1
    virtual void OnReleased(const u16* keys) = 0;  // slot 2
};
extern Keypad* gKeypad;
inline bool AnyKey(u16 state, u16 mask) { return (state & mask) != 0; }  // 0x0806969c

// Which of the ten keys were pressed twice within 15 frames (0x03002004,
// 0x2c bytes; 0x08000fb4 updates it each frame).
struct KeyDoubleTaps {
    static void Create();
    static void Destroy();
    void Update();
    s32 window[10] = {};  // +0x00 frames left to press again
    u32 taps = 0;         // +0x28 this frame's double taps
};
extern KeyDoubleTaps* gKeyDoubleTaps;

// Game variables backed by the save data (0x0300200c, created on first use):
// a table of eight getter/setter pairs at 0x0806a45c, chosen by level data.
struct GameVariable {
    u32  (*get)();
    void (*set)(u32 value);
};
extern const GameVariable kGameVariables[8];
u32  SaveField08();              // 0x08001e70
void SetSaveField08(u32 v);      // 0x08001e94

}  // namespace game
