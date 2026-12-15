// The demo-listener list (0x08061814..0x0806186c) and the accessors of the
// ROM's resource pack (0x0806186c..0x080618b8).
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------------------
// Demo listeners: an ObjectList at 0x03001340, made on first use. The guard
// word sits at 0x03001348; the destructor is registered with the exit-handler
// stub 0x08050f08, which does nothing (the game never exits).

namespace {
struct ListenerList : ObjectList {
    ListenerList() {  // 0x08061814
        lock = 0;
        InitList(this);
    }
    ~ListenerList() { DestroyList(this); }  // 0x0806182c
};
}

ObjectList* DemoListeners() {  // 0x0806183c
    static ListenerList list;  // 0x03001340, guard 0x03001348
    return &list;
}

// ---------------------------------------------------------------------------
// Resource pack at 0x0806e934. Entry 0 is the header ("DPAK", count at +4).

namespace {
struct ResourceEntry {
    u8  kind;    // +0 1..8 (equal to the id for ids 1..5)
    u8  pad[3];
    u32 offset;  // +4 from the pack's start
    u32 size;    // +8
    u32 extra;   // +0xc always 0
};
const u8* const kPack = reinterpret_cast<const u8*>(0x0806e934);
inline const ResourceEntry& Entry(u32 id) { return reinterpret_cast<const ResourceEntry*>(kPack)[id]; }
}

u32 ResourceCount() { return *reinterpret_cast<const u16*>(kPack + 4); }  // 0x0806186c
u32 ResourceKind(u32 id) { return Entry(id).kind; }                     // 0x08061878
u32 ResourceExtra(u32 id) { return Entry(id).extra; }                   // 0x08061888
const void* GetResource(u32 id) { return kPack + Entry(id).offset; }    // 0x08061898
u32 ResourceSize(u32 id) { return Entry(id).size; }                     // 0x080618a8

}  // namespace game
