// Hand-written model of the engine layer that the game classes are built on:
// EngineObject -> EngineListObject -> Entity, the per-class state machine, the
// level-data record every placed object is created from, and declarations of the
// engine functions the hand-converted classes call (ROM addresses noted).
//
// Behaviour follows the ROM; names are inferred from use. Unknown virtual slots
// keep the name vfNN (NN = slot number in hex). The binary layout is not
// reproduced: the original was built with g++ 2.95 (vptr at +4, 8-byte
// pointer-to-members {s16 delta, s16 index, fn}); offsets are given in comments.
#pragma once
#include <new>
#include "gba/hardware.hpp"

namespace game {

using TypeId = const void*;  // address of a class's kTypeName string pointer
using Fixed = s32;           // 24.8 fixed point: positions are pixels << 8
constexpr Fixed ToFixed(s32 pixels) { return pixels << 8; }
constexpr s32 FromFixed(Fixed f) { return f >> 8; }

constexpr u32 kFramesPerSecond = 60;

// 16.16 fixed-point multiply as the ROM does it (64-bit product via 0x08067ac4,
// bits 16..47 kept).
// 24.8 multiply through a 64-bit product (0x08067ac4 is __muldi3).
constexpr s32 FixMul(s32 a, s32 b) { return s32((static_cast<long long>(a) * b) >> 8); }
constexpr s32 FixMul16(s32 a, s32 b) { return s32((static_cast<long long>(a) * b) >> 16); }

// Message ids handled in HandleMessage (slot 25). Level data names the
// messages objects send each other; these few are handled by the classes.
enum Message : u32 {
    kMsgTrigger   = 0xfa0,  // 4000: default "fire" message (PlacedTimer, Hint...)
    kMsgStart     = 0xfa1,
    kMsgStop      = 0xfa2,  // stop / reset
    kMsgChaseStop  = 0xfb0,  // SideScrollingBackgroundChaseable: stop running
    kMsgWalkerWait = 0xfd8,  // SideScrollingAutoWalker: stop (any other message: walk to x = msg)
    kMsgShown     = 0xfa9,  // HUD: show (received) / was shown (sent)
    kMsgHidden    = 0xfaa,  // HUD: hide (received) / was hidden (sent)
    kMsgMapAppear  = 0xfe8,  // world map: show the next stone (its appear animation)
    kMsgMapReveal  = 0xfe9,  // world map: reveal the path after a finished level
    kMsgMapForward = 0xfea,  // world map: the walker leaves a stone going forward
    kMsgMapBack    = 0xfeb,  // world map: the walker leaves a stone going back
    kMsgDestroyA  = 0xfba,
    kMsgDestroyB  = 0xfbb,
};
inline bool IsDestroyMessage(u32 msg) { return msg == kMsgDestroyA || msg == kMsgDestroyB; }

// Header shared by every placed object's level data (the `def` pointer most
// classes keep at +0x2c). Each class's own fields follow from +0x14.
struct PlacedObjectDef {
    u32 classString;  // +0x00 class string id (the level loader maps it to a class)
    u8  shape;        // +0x04 how a box is sized (TriggerBox: 0 explicit, 5 from the sprite);
                      //       the loader skips kinds 1 and 3
    u8  layer;        // +0x05 background layer the object belongs to
    u16 x;            // +0x06 pixels
    u16 y;            // +0x08 pixels
    u16 sprite;       // +0x0a sprite resource (0xffff: the loader skips the record)
    u8  unknown_0c[2];
    u8  startsSpawned;  // +0x0e made when its group is spawned, wherever it is
    u8  unloads;        // +0x0f 0: stays loaded off screen (entity flag 1)
    u8  streamed;       // +0x10 bit 0: Level::Record::kStreamed
    u8  onDemand;       // +0x11 bit 0: Level::Record::kOnDemand
    u8  unknown_12[2];
};

// A list of target entity ids inside level data; resolved by the engine.
struct TargetList {
    u32 count;
    u32 ids;  // layout not recovered (0x08061418 resolves it)
};

// Handle list used by EngineListObject (+0x10) and the world-map listener list
// (0x03002074). Entries are slots in two global tables: gHandleObjects
// (0x03001f70) holds the object, gHandleLinks (0x03001f74) holds the next
// handle << 1, with bit 0 set on an entry removed while the list was locked.
// 0x080511c0 inits, 0x080511e4 destroys, 0x080516c0 purges removed entries.
struct ObjectList {
    u16 tail = 0xfffe;  // bit 0: has removed entries; bits 1-15: last handle
    u16 head = 0x7fff;  // first handle, 0x7fff when empty
    u16 lock = 0;       // iterations in progress; removals are deferred while set
    u16 pad = 0;

    // The inlined walk every caller uses: skips removed entries and holds the
    // lock so callbacks can remove objects safely.
    template <class Fn> void ForEach(Fn fn);
};
void ListAdd(ObjectList* list, void* node);          // 0x080513c0
void ListRemoveNow(ObjectList* list, void* node);    // 0x080515f4
void ListRemoveLater(ObjectList* list, void* node);  // 0x0805145c: while the list is walked
inline void ListRemove(ObjectList* list, void* node) {
    if (list->lock == 0) ListRemoveNow(list, node);
    else ListRemoveLater(list, node);
}
class Entity;
// Told when an entity whose child list it sits in is killed (the node is the
// first word, the vptr the second, in the ROM). Level and WeakLink are such
// listeners: every object in an entity's child list must be one.
class KillListener {
 public:
    // slot 0: the entity is being destroyed.
    virtual void OnDestroyed(Entity* entity) { (void)entity; }  // 0x080698c4 (the level's copy)
    virtual void OnKilled(Entity* entity) = 0; // slot 1
    virtual ~KillListener() {}                 // slot 2
 protected:
    u8 node_[4];  // +0x00 handle-list node
};

extern void** gHandleObjects;  // 0x03001f70
extern u32*   gHandleLinks;    // 0x03001f74
extern u16    gFreeHandle;     // 0x03001f78
void CreateHandleTables(u32 count);  // 0x0805112c
void DestroyHandleTables();          // 0x08051198
void InitList(ObjectList* list);     // 0x080511c0
void ClearList(ObjectList* list);    // 0x080511f0
void DestroyList(ObjectList* list);  // 0x080511e4
void PurgeList(ObjectList* list);    // 0x080516c0

template <class Fn> void ObjectList::ForEach(Fn fn) {
    auto skipRemoved = [](u32 h) {
        while (h != 0xfffe && (gHandleLinks[h >> 1] & 1)) h = gHandleLinks[h >> 1] & 0xfffe;
        return h;
    };
    u32 h = skipRemoved(u32(head << 1) & 0xfffe);
    if (h == 0xfffe) return;
    ++lock;
    for (; h != 0xfffe; h = skipRemoved(gHandleLinks[h >> 1] & 0xfffe)) fn(gHandleObjects[h >> 1]);
    if (--lock == 0) PurgeList(this);
}

class Entity;

// ------------------------------------------------------------------ engine functions
void* PoolAlloc(u32 size);   // 0x08052aa8: fixed-size object pool used by every factory

// The bytes to allocate for a T that the ROM allocated `RomSize` bytes for:
// our classes are laid out by a newer compiler and can be larger.
// (-DGAME_SIZE_CHECK lists the classes that grew.)
template <class T, u32 RomSize> constexpr u32 SizedFor() {
#ifdef GAME_SIZE_CHECK
    static_assert(sizeof(T) <= RomSize, "class larger than the ROM's allocation");
#endif
    return sizeof(T) > RomSize ? u32(sizeof(T)) : RomSize;
}
void  PoolFree(void* p);     // 0x08052abc
void* HeapAlloc(u32 size);   // 0x08063300
void  HeapFree(void* p);     // 0x080633cc
// 0x08050bd8: sys::Copy (src/system/misc.cpp).
void  MemCopy(void* dst, const void* src, u32 size);
// 0x08050f2c (src/engine/runtime_helpers.cpp): MemCopy unless dst == src.
void* CopyIfDifferent(void* dst, const void* src, u32 size);
void* MemFill(void* dst, u8 value, u32 size);  // 0x08050f40
u16   Crc16(const u8* data, u32 size);  // 0x08050d10 (table at 0x083da86c)
void  SendMessageToTargets(const TargetList* targets, Entity* sender, u32 msg);  // 0x08005840
// 0x080058ac: shuffle the targets (at most 32) and send msg to a random number
// of them between minCount and maxCount.
void  SendMessageToRandomTargets(const TargetList* targets, u32 minCount, u32 maxCount,
                                 Entity* sender, u32 msg);
// On the update list (src/engine/object_lists.cpp): pause every object
// whose priority is not 0 / resume every object (a modal box pauses the
// world this way), delete the objects killed since the last call, and run
// every active, unpaused object's Update.
void  PauseAllObjects();     // 0x08053628
void  ResumeAllObjects();    // 0x08053664
void  FlushKilledObjects();  // 0x08053494
void  UpdateObjectsNow();    // 0x08053450
// Trigonometry and square roots (src/engine/math.cpp). Angles are 256ths of
// a turn.
s32   Sin(u8 angle);  // 0x0805b638: 1.15 fixed point
inline s32 Cos(u8 angle) { return Sin(u8(angle + 0x40)); }  // 0x0805b65c
// 0x0805b670: the tangent table read at index angle & 0x7f (the table is in
// 512ths of a turn, so this is the tangent of half the angle), 24.8.
s32   Tan(u8 angle);
u8    ArcTan(s32 tangent);      // 0x0805b680: tangent in 24.8
u8    ArcTan2(s32 y, s32 x);    // 0x0805b6f8
Fixed SqrtFixed(u32 n);         // 0x0805b75c: square root of an integer, 24.8
u32   Sqrt(u32 x);              // 0x0805b870: integer square root
u32   SqrtScaled(u32 x, u32 bits);  // 0x0805b7a4: sqrt(x << (bits & ~1))
// 0x080612a0 on the string table (0x0200097c): a text by id. The banner and
// speech-bubble texts are glyph indices, zero-terminated.
const u8* GetText(u32 id);
// 0x080612d4 on the string table: switch to a language's texts (7 + language).
bool SelectTextBank(u32 bank);
s32   Sprintf(char* out, const char* format, ...);                            // 0x08050124
// 0x080501bc: the format engine behind Sprintf (src/engine/format.cpp); calls
// out(c, context) for each character and returns how many it wrote.
s32   FormatCore(void (*out)(char c, void* context), void* context, const char* format, __builtin_va_list args);
s32   DebugMenuChoice(const char* title, void* state, u32 options);             // 0x0804fb88
// The developer debug console (text on screen; not reachable in the retail
// game's normal flow).
void  DebugPrintf(const char* format, ...);  // 0x0804fdec
void  DebugMainMenu();                       // 0x08000cc0
void  DebugWaitForKey();                     // 0x0804fb44: "press a key" and wait
bool  DebugKeyPressed(u16 key);              // 0x0804fb64 (1 A, 2 B)
// The allocation tracker (0x08052854 count, 0x08052864 one record as text).
void  ResetAllocationTracker();  // 0x08052890 (static constructor)
s32   TrackedAllocationCount();
const char* DescribeTrackedAllocation(u16 index);
// The frame profiler (src/engine/profiler.cpp): a hardware timer counting
// in 64-cycle units, and one Profile record per measured function.
struct Profile;
struct Profiler {
    u8 enabled;                 // +0x00
    volatile u16* timer;        // +0x04 TMxCNT_L
    u32 count;                  // +0x08 records
    Profile* records;           // +0x0c
    const void* vptr;           // +0x10 (vtable 0x02005a64)
    void Construct();           // 0x08052494
    void Destruct();            // 0x080524a8
    bool Init(u32 count, u32 timerIndex);  // 0x080524c8
    void Shutdown();            // 0x0805254c
    void Begin(u32 index);      // 0x08052568
    void End(u32 index);        // 0x08052584
    void EndFrame();            // 0x080525a0
    bool Enabled() const;       // 0x08052680
};
extern Profiler gProfiler;      // 0x03000000
Profile* ProfileFor(Profiler* profiler, u32 index);  // 0x080525c8
s32   ProfileMaxCycles(const Profile* p);            // 0x08052654
s32   ProfileAverageCycles(const Profile* p);        // 0x0805265c
// Allocation from the heap, recorded by the allocation tracker (0x080526c4).
void* TrackedAlloc(u32 size);
void  TrackedFree(void* p);  // 0x080526e8
// A pool of fixed-size blocks (the physics world's bodies).
struct BlockPool {
    static BlockPool* Create(u32 blockSize, u32 count, bool clear);  // 0x08063a54
    void  Destroy();         // 0x08063ab0
    void  Reset();           // 0x08063abc: every block free again
    void* Alloc();           // 0x08063af4: null when full
    void  Free(void* block); // 0x08063b14

    void* free;      // +0 first free block (each free block holds the next)
    u16 blockSize;   // +4
    u16 count;       // +6
    // the blocks from +8
};
// The ROM's resource pack at 0x0806e934 (src/engine/resources.cpp): a "DPAK"
// header whose +4 holds the entry count, then 16-byte entries
// {u8 kind; u32 offset from the pack; u32 size; u32 unused}, indexed from 1.
u32         ResourceCount();          // 0x0806186c (15 in this ROM)
u32         ResourceKind(u32 id);     // 0x08061878, never called
const void* GetResource(u32 id);      // 0x08061898: a resource of the ROM's table by id
// Compressed resources (src/engine/decompress.cpp): 'ZB', 'ZW', 'DT' or stored.
u16   CompressionType(const void* src);   // 0x08066764: 3 = stored (a u32 size, then the data)
u32   DecompressedSize(const void* src);  // 0x0806678c: 0 when stored
void  Decompress(const void* src, void* dst);  // 0x08066706
void* DecompressToHeap(const void* src);  // 0x0806673c: a new heap block, or 3 when stored
void* LoadResourceToHeap(u32 id);         // 0x080666f8
// 0x08066c52: a sorted list of tile indices (size bytes) as keep/drop runs of
// tileBytes-sized tiles, for DecompressRuns.
u32*  BuildTileRuns(const u16* indices, u32 size, u32 tileBytes);
void  DecompressRuns(const void* src, void* dst, const void* runs);  // 0x080669c8
u32         ResourceSize(u32 id);     // 0x080618a8, never called
u32         ResourceExtra(u32 id);    // 0x08061888: always 0, never called
// Handler lists the engine calls in priority order (0x94 bytes; src/engine/
// handler_lists.cpp). Three exist: the main loop's (0x08060e4c, at
// 0x03002140), the VBlank interrupt's (0x0806120c, 0x03002148) and the timer 2
// interrupt's (0x08060f08, 0x03002144; the sound driver's).
struct HandlerList {
    struct Entry {
        void (*fn)();
        u8 priority;  // lower runs first
        u8 removed;
        u8 pad[2];
    };
    HandlerList();                                          // 0x08060f60
    void Add(void (*handler)(), u8 priority, u8 flag = 0);  // 0x08060f7c: sorted in at the next Process
    void Remove(void (*handler)());                         // 0x08060fb0: dropped at the next Process
    void Process();                                         // 0x08061000: call every handler
    // Slot 0: for the main loop, run frames until it is stopped; for the
    // interrupt lists, install the handler and enable the interrupt.
    void Run();
    void Stop() { quit_ = 1; }  // main loop only

    Entry entries_[16];
    s32 count_ = 0;     // +0x80
    s32 pending_ = 0;   // +0x84 added after the sorted ones
    u8 dirty_ = 0;      // +0x88 some are marked removed
    u8 pad_89[3];
    union {             // +0x8c
        u32 slot_;      // the interrupt-table slot (interrupt lists)
        u8 quit_;       // set to leave the main loop
    };
    const void* vptr_;  // +0x90

 private:
    void Compact();                                    // 0x08061058
    void InsertPending();                              // 0x0806109c
    void Insert(void (*fn)(), u8 priority);            // 0x080610d8
};
HandlerList* MainLoopHandlers();  // 0x08060e4c
HandlerList* VBlankHandlers();    // 0x0806120c
HandlerList* TimerHandlers();     // 0x08060f08
// The game's objects hook the main loop.
inline void AddInterruptHandler(void (*handler)(), u8 priority, u8 flag) {
    MainLoopHandlers()->Add(handler, priority, flag);
}
inline void RemoveInterruptHandler(void (*handler)()) { MainLoopHandlers()->Remove(handler); }
void  ClearCollisionBoxes();  // 0x080695d4: the collision manager's frame handler: boxCount = 0

// The game's random number generator (src/engine/random.cpp): a 4-byte
// object at 0x03002128, created on first use, whose state is two globals.
class Random {
 public:
    static Random* Instance();                // 0x0806961c: seeds 0x10dcd, 0x1117
    Random(u32 seed1, u32 seed2);             // 0x0805b894
    void Seed(u32 seed1, u32 seed2);          // 0x0805b8a4
    void GetSeed(u32* seed1, u32* seed2) const;  // 0x0805b8c4
    u32  Next();                              // 0x0805b8dc
    u32  Below(s32 n);                        // 0x0805b914: uniform in [0, n)
    s32  Range(s32 lo, s32 hi);               // 0x0805b948: uniform in [lo, hi], either order
    s32  RangeFrom(s32 base, s32 count);      // 0x0805b970: Range(base, base + count)
    s32  Around(s32 centre, s32 spread);      // 0x0805b97c: Range(centre - spread, centre + spread)
    u32  Bit();                               // 0x0805b990: one random bit
    s32 Jitter(s32 base, s32 spread) {        // base +- spread, as several classes inline it
        return spread == 0 ? base : base + Range(0, spread * 2 - 1) - spread;
    }
 private:
    u32 unused_;
};
u32 RandomBelow(u32 n);  // 0x0805b784: Next() % n on the game's generator

// ------------------------------------------------------------------ EngineObject
// vtable 0x02005afc. Root of every engine object.
class EngineObject {
 public:
    EngineObject();                  // inlined in EngineListObject's constructor
    virtual void Pause();            // slot 0  0x08069670: first Pause() calls OnPause()
    virtual void Resume();           // slot 1  0x08069648: last Resume() calls OnResume()
    virtual ~EngineObject();         // slot 2  0x08069f1c: unregisters from the object registry
    virtual void Update() = 0;       // slot 3
    virtual void DebugMenu() = 0;    // slot 4
    virtual void OnResume() {}       // slot 5  0x08069698
    virtual void OnPause() {}        // slot 6  0x08069694

    bool IsPaused() const { return pauseCount_ != 0; }
    bool IsActive() const { return active_ != 0; }

 protected:
    u32 id_ = 0xffffffff;  // +0x08
    u8  active_ = 1;       // +0x0c cleared by Kill()
    u8  pauseCount_ = 0;   // +0x0d
};

// ------------------------------------------------------------------ EngineListObject
// vtable 0x02005a94. An object on one of the engine's update lists.
class EngineListObject : public EngineObject {
 public:
    explicit EngineListObject(u8 priority);  // 0x080529dc
    ~EngineListObject() override;            // 0x08052a50
    void DebugMenu() override;               // slot 4  0x08052b1c: "Entity Options:" -> kill
    virtual u32 vf07() { return 0; }         // slot 7  0x08052fb8
    virtual u32 vf08() { return 0; }         // slot 8  0x08052fb4
    virtual const char* GetStateName() const;  // slot 9  0x08052fac
    virtual void OnKilled() {}               // slot 10 0x08052fa8
    // slot 11 0x08052fa4: SideScrollingCreature writes a position to out.
    virtual void vf0B(void* out) { (void)out; }

    void Kill();  // 0x08052ad0: unlink, OnKilled(), mark dead, deactivate
    u8 Priority() const { return priority_; }  // 0x08052f60
    void SetPriority(u8 p);                    // 0x08052f64: also moves it in the update lists
    ObjectList& children() { return children_; }
    bool IsDead() const { return dead_ != 0; }

 protected:
    ObjectList children_;  // +0x10
    u8 dead_ = 0;          // +0x18
    u8 priority_;          // +0x19 update list (0x20 for placed objects)
};

// ------------------------------------------------------------------ object lists
// Every EngineObject is on the object registry (a handle list, singleton
// made by 0x08052fd4); every EngineListObject also has a node on the update
// list (0x020003c8), which is kept sorted by priority.
struct ObjectRegistry : ObjectList {
    ObjectRegistry();                   // 0x08052fbc
    static ObjectRegistry* Instance();  // 0x08052fd4 (0x03002120)
    void PauseAll();                    // 0x08052ff8, never called
    void ResumeAll();                   // 0x080531f4, never called
};

struct UpdateList {
    struct Node {
        Node* next;
        EngineListObject* object;
    };
    static constexpr u32 kNodes = 0x140;

    UpdateList();                                // 0x080533f0
    Node* Unlink(EngineListObject* obj);         // 0x08053570
    void  Insert(Node* node);                    // 0x080535b4
    void  Reposition(EngineListObject* obj);     // 0x08053610
    void  UpdateAll();                           // 0x08053450
    void  DeleteKilled();                        // 0x08053494
    u32   Objects(EngineListObject** out, u32 max) const;  // 0x080534e4, never called
    void  PauseAll();                            // 0x08053628
    void  ResumeAll();                           // 0x08053664

    u32  unknown_0;           // +0x000
    Node nodes[kNodes];       // +0x004
    Node* freeNodes;          // +0xa04
    Node* active;             // +0xa08 sorted by priority, lowest first
    Node* killed;             // +0xa0c waiting for DeleteKilled
};
extern UpdateList* gUpdateLists;  // 0x020003c8

// Tell the children (KillListeners) that obj is being destroyed (slot 0)
// or killed (slot 1).
void DetachFromParent(EngineListObject* obj);  // 0x08052b70
void KillChildren(EngineListObject* obj);      // 0x08052d68

// ------------------------------------------------------------------ Entity
// vtable 0x02005b3c, type name "Entity" (0x083daacc). Base of every game class.
class Entity : public EngineListObject {
 public:
    static const char* const kTypeName;
    static TypeId GetTypeId() { return &kTypeName; }  // 0x080537ac

    enum Flag : u32 {
        kFlagActive    = 1u << 0,  // set by most constructors
        kFlagDestroyed = 1u << 2,  // set just before Kill() when an object removes itself
        kFlagSpawned   = 1u << 4,  // made by a Spawner (inferred)
    };

    Entity(u16 type, Fixed x, Fixed y, u8 priority);  // 0x08053714 (inlined by most subclasses)
    ~Entity() override;                               // 0x080536ac

    u32 vf07() override { return 1; }                  // slot 7  0x08053754
    u32 vf08() override { return 1; }                  // slot 8  0x08053758
    virtual u32 vf0C() const { return 4; }             // slot 12 0x080537a8
    virtual const char* GetClassName() const { return "Entity"; }  // slot 13 0x0805379c
    virtual void* Cast(TypeId id) { return id == GetTypeId() ? this : nullptr; }  // slot 14 0x08053694
    virtual void SetX(Fixed x) { x_ = x; }             // slot 15 0x080536d8
    virtual Fixed GetX() const { return x_; }          // slot 16 0x080536dc
    virtual void SetY(Fixed y) { y_ = y; }             // slot 17 0x080536e0
    virtual Fixed GetY() const { return y_; }          // slot 18 0x080536e4
    struct Position { Fixed x, y; };
    virtual Position GetPosition() const { return {x_, y_}; }               // slot 19 0x080536e8
    virtual void SetPosition(const Position& p) { x_ = p.x; y_ = p.y; }     // slot 20 0x080536f4
    virtual void vf15() {}                             // slot 21 0x08053764
    virtual void vf16() {}                             // slot 22 0x08053760
    // slot 23 0x0805375c: called once every object of the level exists (objects
    // resolve links to each other here).
    virtual void OnLevelLoaded() {}
    // slot 24 0x08053700: write the state kept across checkpoints (LogicSwitch).
    virtual void SaveState(u32* out) const { (void)out; }
    virtual void HandleMessage(Entity* sender, u32 msg) { (void)sender; (void)msg; }  // slot 25 0x08053704

    // The removal sequence objects inline when they take themselves out
    // (0x08053768 is an out-of-line copy).
    void Destroy() { flags_ |= kFlagDestroyed; Kill(); }
    // Flag helpers (0x0805377c, 0x08053784, 0x0805378c, 0x08053790).
    void ClearFlags(u32 m) { flags_ &= ~m; }
    void SetFlags(u32 m) { flags_ |= m; }
    u32  Flags() const { return flags_; }
    bool AnyFlag(u32 m) const { return (flags_ & m) != 0; }

    u16 type() const { return type_; }
    // The level fills these in for the objects it makes: type_ is the record
    // index in its group, link_ the group slot, and flags_ bits 0 (stays loaded
    // off screen), 3 (can come back) and 4 (streamed) say how it is unloaded.
    u16 link() const { return link_; }
    void setLink(u16 l) { link_ = l; }
    u32& flags() { return flags_; }

    // What the Spawner does to each copy it makes (flag bit 4 meaning inferred).
    void MarkSpawned(u16 link) { flags_ |= kFlagSpawned; link_ = link; }

 protected:
    Fixed x_;               // +0x1c
    Fixed y_;               // +0x20
    u16   type_;            // +0x24 object type id from the level data
    u16   link_ = 0xffff;   // +0x26 (guess) linked object id, 0xffff = none
    u32   flags_ = 0;       // +0x28
};

// Factory signature shared by every placed object (factory table 0x0806a818).
// The first four arguments are not used by most create functions.
using CreateFn = Entity* (*)(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);

// A small stack of bytes (0x14 bytes; engine 0x0806954c..0x080699c8): the
// menu screen's page history.
struct ByteStack {
    ByteStack();                  // 0x08069988
    bool Empty() const;           // 0x0806954c
    void Top(u8* out) const;      // 0x08069564
    s32  Size() const;            // 0x08069584
    void Push(const u8* value);   // 0x080699a4
    void Pop();                   // 0x080699c8
    bool Full() const;            // 0x08069990
    u8 items[0x10];  // +0x00
    s32 top;         // +0x10 -1 when empty
};

// Watches the keypad for button combinations (0x74 bytes, engine
// 0x080537b4..0x0805387c, vtable 0x02005c14) and tells its listeners
// (KeyComboListener, list at +0x1c) which one was entered.
class KeyComboWatcher;
class KeyComboListener {
 public:
    virtual void OnCombo(KeyComboWatcher* watcher, u32 id) = 0;  // slot 0
 protected:
    u8 node_[4];  // handle-list node, before the vptr
};
// One set of keys (0x30 bytes, vtable 0x02005ce4): held, newly pressed and
// released, and the KeypadListeners told when they change. The keypad has
// four (src/engine/keypad.cpp).
struct KeyChannel : EngineListObject {
    KeyChannel() : EngineListObject(0x80) {
        listeners.lock = 0;
        InitList(&listeners);
    }
    ~KeyChannel() override { DestroyList(&listeners); }  // 0x08069fec
    void Update() override {}                            // 0x08069fe8

    // Store all three, then tell the listeners (pointing at the fields).
    void Assign(u16 h, u16 p, u16 r);
    void CopyFrom(const KeyChannel& other) { Assign(other.held, other.pressed, other.released); }
    // New held keys: pressed and released follow from the old ones, and each
    // is announced as soon as it is stored.
    void Advance(u16 newHeld);
    void SetHeld(u16 keys);      // store and announce one of the three
    void SetPressed(u16 keys);
    void SetReleased(u16 keys);

    ObjectList listeners;  // +0x1c KeypadListener objects
    u16 held = 0;          // +0x24
    u16 pad_26;
    u16 pressed = 0;       // +0x28
    u16 pad_2a;
    u16 released = 0;      // +0x2c
    u16 pad_2e;
};
using KeyComboSource = KeyChannel;
class KeyComboWatcher : public EngineListObject {
 public:
    // Special steps in a combination.
    static constexpr u16 kRepeat = 0x1000;  // the key of the previous step again
    static constexpr u16 kAnyOf  = 0x2000;  // any of the keys in the low bits
    static constexpr u32 kMaxCombos = 16;

    explicit KeyComboWatcher(void* keySource);  // 0x080537b4 (gKeypad + 0x24)
    ~KeyComboWatcher() override;                // 0x080537ec
    void Update() override;                     // 0x0805387c: match the keys pressed
    // 0x08053828: a combination is {key to hold (0 = none), steps..., 0xffff};
    // timeout is the frames allowed between steps (0 = no limit). Returns its id.
    u32 Add(const u16* combo, u16 timeout = 0);
    ObjectList& listeners() { return listeners_; }

 private:
    struct Combo {               // 0x18 bytes
        u16 hold;                // +0x00
        const u16* steps;        // +0x04
        u32 length;              // +0x08
        u32 progress;            // +0x0c steps matched so far
        u16 timeout;             // +0x10
        u16 timer;               // +0x12 frames since the last step
        u16 lastKey;             // +0x14
    };
    bool Advance(Combo* c, u16 key);  // 0x08053b7c
    void Notify(u32 id);              // 0x0805397c

    ObjectList listeners_;       // +0x1c
    u32 count_ = 0;              // +0x24
    Combo* combos_;              // +0x28
    u32 unknown_2c = 0;          // +0x2c
    u8 unknown_30[0x70 - 0x30];
    KeyComboSource* source_;     // +0x70
};

// ------------------------------------------------------------------ StateMachine
// The state component embedded in every class that has states. Its layout is the
// same in each (Balloon +0xe4, PlacedTimer +0x2c):
//   +0x00 enter hook PMF   +0x08 leave hook PMF   +0x10 two bytes
//   +0x12 in-update flag   +0x14 frames in state  +0x18 current state record
// A state record is {enter PMF, update PMF, exit PMF, name} and lives in .rodata.
template <class Owner>
class StateMachine {
 public:
    using Handler = void (Owner::*)();
    struct State {
        Handler enter;
        Handler update;
        Handler exit;
        const char* name;
    };

    // What constructors do: set the record and run its enter handler, with no
    // exit handler or hooks (the record starts zeroed).
    // Set the record without running anything (UIButton's constructor).
    void Set(const State& s) { current_ = s; }

    void Start(Owner* owner, const State& s) {
        current_ = s;
        (owner->*current_.enter)();
    }

    // The state change every class inlines at each transition.
    void Change(Owner* owner, const State& next) {
        if (leaveHook_) (owner->*leaveHook_)();
        if (current_.exit) (owner->*current_.exit)();
        current_ = next;
        frames_ = inUpdate_ ? 0 : 1;
        if (enterHook_) (owner->*enterHook_)();
        (owner->*current_.enter)();
    }

    // Body of the owning class's Update() (slot 3).
    void Update(Owner* owner) {
        inUpdate_ = 1;
        (owner->*current_.update)();
        ++frames_;
        inUpdate_ = 0;
    }

    const char* name() const { return current_.name; }
    u32 frames() const { return frames_; }
    bool Is(const State& s) const { return current_.name == s.name; }

 private:
    Handler enterHook_ = nullptr;  // +0x00
    Handler leaveHook_ = nullptr;  // +0x08
    u8 unknown10_ = 0, unknown11_ = 0;
    u8 inUpdate_ = 0;              // +0x12
    u32 frames_ = 0;               // +0x14
    State current_{};              // +0x18
};

// The run-time type boilerplate every game class has: its type-name string
// (whose address is the type id), Cast() up the chain, and GetClassName().
#define GAME_CLASS(Name, Base)                                               \
    static const char* const kTypeName;                                      \
    static TypeId GetTypeId() { return &kTypeName; }                         \
    void* Cast(TypeId id) override { return id == GetTypeId() ? this : Base::Cast(id); } \
    const char* GetClassName() const override { return #Name; }
#define GAME_PLACED_CLASS(Name) GAME_CLASS(Name, Entity)

// Save backup (src/engine/backup.cpp). Blocks are four halfwords; 0 is
// success.
u16 EepromInit(u16 size);                           // 0x080671a8: 4 or 64 (Kbit)
u16 EepromReadBlock(u16 block, u16* out);           // 0x08067270
u16 EepromWriteBlock(u16 block, const u16* in);     // 0x08067320
u16 EepromVerifyBlock(u16 block, const u16* in);    // 0x08067494
u16 SetBackupTimerInterrupt(u8 timer, void (**handler)());  // 0x08067614

}  // namespace game
