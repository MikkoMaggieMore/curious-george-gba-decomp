// Handler lists (0x08060de0..0x08061288): the main loop and the interrupt
// handlers are each a priority-sorted list of plain functions.
#include "game/engine.hpp"
#include "gba/hardware.hpp"

namespace game {

using Irq = void (*)();
extern Irq gIrqTable[];  // 0x0300299c: one handler per interrupt slot
void IgnoreIrq() {}      // 0x08060e48
void Nothing0805107c();  // 0x0805107c

HandlerList* gMainLoop;      // 0x03002140
HandlerList* gTimerIrqs;     // 0x03002144
HandlerList* gVBlankIrqs;    // 0x03002148
extern volatile u16 gBiosIrqFlags;  // 0x03007ff8

void SetInterruptHandler(u32 slot, Irq handler) { gIrqTable[slot] = handler; }
void ClearInterruptHandler(u32 slot) { gIrqTable[slot] = &IgnoreIrq; }

namespace {
// The kinds of list (by vtable): the main loop (0x020060d4), the timer 2
// interrupt (0x020060e4) and the VBlank interrupt (0x02006104); the latter
// two derive from the interrupt list base (0x08060de0, vtable 0x020060b4).
const void* const kMainLoop = reinterpret_cast<const void*>(0x020060d4);
const void* const kTimerList = reinterpret_cast<const void*>(0x020060e4);
const void* const kVBlankList = reinterpret_cast<const void*>(0x02006104);
}  // namespace

HandlerList::HandlerList() {}  // 0x08060f60

void HandlerList::Add(void (*handler)(), u8 priority, u8 flag) {  // 0x08060f7c
    Entry& e = entries_[count_ + pending_];
    e.fn = handler;
    e.priority = u8((priority << 4) + flag);
    e.removed = 0;
    ++pending_;
}

void HandlerList::Remove(void (*handler)()) {  // 0x08060fb0
    for (s32 i = 0; i < count_ + pending_; ++i) {
        if (entries_[i].fn == handler) {
            entries_[i].removed = 1;
            dirty_ = 1;
        }
    }
}

void HandlerList::Process() {  // 0x08061000
    if (pending_ > 0) {
        InsertPending();
        pending_ = 0;
    }
    if (dirty_) {
        Compact();
        dirty_ = 0;
    }
    dirty_ = 0;
    for (s32 i = 0; i < count_; ++i) entries_[i].fn();
}

void HandlerList::Compact() {  // 0x08061058
    s32 kept = 0;
    for (s32 i = 0; i < count_; ++i) {
        if (entries_[i].removed) continue;
        if (kept != i) entries_[kept] = entries_[i];
        ++kept;
    }
    count_ = kept;
}

// The pending entries sit after the sorted ones; each is moved into place.
void HandlerList::InsertPending() {  // 0x0806109c
    Entry* e = &entries_[count_];
    for (s32 i = 0; i < pending_; ++i, ++e)
        if (!e->removed) Insert(e->fn, e->priority);
}

// After every entry of the same or a lower priority.
void HandlerList::Insert(void (*fn)(), u8 priority) {  // 0x080610d8
    s32 at = 0;
    while (at < count_ && entries_[at].priority <= priority) ++at;
    for (s32 i = count_; i > at; --i) entries_[i] = entries_[i - 1];
    entries_[at].fn = fn;
    entries_[at].priority = priority;
    entries_[at].removed = 0;
    ++count_;
}

// ---------------------------------------------------------------------------
// The three lists

namespace {
void TimerIrq() { gTimerIrqs->Process(); }  // 0x08060ef0 (slot 2 0x08060f00 returns it)

void VBlankIrq() {  // 0x080611e8 (slot 2 0x08061204 returns it)
    Nothing0805107c();
    gVBlankIrqs->Process();
    gBiosIrqFlags = 1;
}

HandlerList* MakeList(const void* vtable, u32 slot) {
    HandlerList* l = new HandlerList;
    l->vptr_ = vtable;
    l->slot_ = slot;
    return l;
}
}  // namespace

HandlerList* MainLoopHandlers() {  // 0x08060e4c (constructor 0x08060eac)
    if (!gMainLoop) gMainLoop = MakeList(kMainLoop, 0);
    return gMainLoop;
}

HandlerList* TimerHandlers() {  // 0x08060f08 (constructor 0x08060ed0: slot 2)
    if (!gTimerIrqs) gTimerIrqs = MakeList(kTimerList, 2);
    return gTimerIrqs;
}

HandlerList* VBlankHandlers() {  // 0x0806120c (constructor 0x080611c0: slot 0)
    if (!gVBlankIrqs) gVBlankIrqs = MakeList(kVBlankList, 0);
    return gVBlankIrqs;
}

// Slot 0 of each kind.
void HandlerList::Run() {
    if (vptr_ == kMainLoop) {  // 0x08060e84
        quit_ = 0;
        do Process();
        while (!quit_);
    } else if (vptr_ == kTimerList) {  // 0x08060f2c: install (0x08060e04), enable timer 2
        SetInterruptHandler(slot_, &TimerIrq);
        REG_IE = u16(REG_IE | 0x20);
    } else if (vptr_ == kVBlankList) {  // 0x08061230: install, enable VBlank
        SetInterruptHandler(slot_, &VBlankIrq);
        REG_IE = u16(REG_IE | 1);
        REG_DISPSTAT = u16(REG_DISPSTAT | 8);
    }
}

// Slot 1 of the interrupt lists (never called): ClearInterruptHandler
// (0x08060e30) and turn the interrupt off: 0x08060f44 clears IE bit 5 (Ghidra also starts one at
// 0x08060f46) and 0x08061258 IE bit 0 and DISPSTAT bit 3.
void UninstallInterruptList(HandlerList* l) {
    ClearInterruptHandler(l->slot_);
    if (l->vptr_ == kTimerList) {
        REG_IE = u16(REG_IE & ~0x20);
    } else {
        REG_IE = u16(REG_IE & ~1);
        REG_DISPSTAT = u16(REG_DISPSTAT & ~8);
    }
}

// The interrupt table (0x0300299c), as the ROM's IWRAM image starts it:
// ignore everything, except a hang when the cartridge is pulled out and the
// link cable's serial and timer 1 handlers.
void IrqHang();                 // src/engine/iwram.cpp
void LinkTimerInterrupt();      // 0x08051a38 (src/engine/link.cpp)
void LinkSerialInterrupt();     // 0x08051a4c
Irq gIrqTable[14] = {&IgnoreIrq, &IrqHang,   &IgnoreIrq, &LinkSerialInterrupt, &LinkTimerInterrupt,
                     &IgnoreIrq, &IgnoreIrq, &IgnoreIrq, &IgnoreIrq,           &IgnoreIrq,
                     &IgnoreIrq, &IgnoreIrq, &IgnoreIrq, &IgnoreIrq};
}  // namespace game
