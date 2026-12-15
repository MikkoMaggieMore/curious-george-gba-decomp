// The handle lists (0x0805112c..0x08051774): singly linked lists whose nodes
// are slots in two shared tables, used for object children, listeners and
// the object registry. Hand-converted from the ROM.
//
// Slot i holds an object pointer (gHandleObjects[i]) and a link word
// (gHandleLinks[i]): bits 1-15 the next slot (0x7fff ends a list), bit 0 set
// on a slot removed while its list was being walked. Unused slots form the
// free list starting at gFreeHandle. A list keeps its first slot in `head`
// and its last in bits 1-15 of `tail`, whose bit 0 says that some of its
// slots wait to be purged. New entries go at the front.
#include "game/engine.hpp"
#include "system/heap.hpp"

namespace game {

void** gHandleObjects;    // 0x03001f70
u32* gHandleLinks;        // 0x03001f74
u16 gFreeHandle = 0x7fff; // 0x03001f78

namespace {
constexpr u32 kNone = 0x7fff;

u32 Next(u32 h) { return (gHandleLinks[h] & 0xffff) >> 1; }
bool Removed(u32 h) { return gHandleLinks[h] & 1; }
// Set the next slot, keeping the removed bit (the ROM writes the low half).
void SetNext(u32 h, u32 next) {
    gHandleLinks[h] = (gHandleLinks[h] & ~0xffffu) | (gHandleLinks[h] & 1) | ((next << 1) & 0xffff);
}
u32 Tail(const ObjectList* l) { return l->tail >> 1; }
void SetTail(ObjectList* l, u32 h) { l->tail = u16((l->tail & 1) | (h << 1)); }

// Take slot h (after prev, or the first) out of the list and free it.
void Unlink(ObjectList* list, u32 prev, u32 h) {
    if (prev == kNone) list->head = u16(Next(h));
    else SetNext(prev, Next(h));
    if (Tail(list) == h) SetTail(list, prev);
    SetNext(h, gFreeHandle);
    gFreeHandle = u16(h);
}

// The first slot of the list holding obj that is not removed, or kNone;
// *prev gets the slot before it.
u32 Find(const ObjectList* list, const void* obj, u32* prev) {
    u32 before = kNone;
    for (u32 h = list->head; h != kNone; before = h, h = Next(h)) {
        if (gHandleObjects[h] == obj && !Removed(h)) {
            if (prev) *prev = before;
            return h;
        }
    }
    return kNone;
}
}  // namespace

// 0x0805112c: make the tables (called once at start-up).
void CreateHandleTables(u32 count) {  // 0x0805112c
    gHandleObjects = static_cast<void**>(heap::Alloc(s32(count * 4)));
    gHandleLinks = static_cast<u32*>(heap::Alloc(s32(count * 4)));
    for (u32 i = 0; i + 1 < count; ++i) gHandleLinks[i] = (i + 1) << 1;
    gHandleLinks[count - 1] = kNone << 1;
    gFreeHandle = 0;
}

// 0x08051198
void DestroyHandleTables() {  // 0x08051198
    heap::Free(gHandleObjects);
    heap::Free(gHandleLinks);
    gFreeHandle = kNone;
}

// 0x080511c0
void InitList(ObjectList* list) {
    list->tail = 0xfffe;
    list->head = kNone;
}

// 0x080511f0: give every slot back to the free list.
void ClearList(ObjectList* list) {  // 0x080511f0
    if (list->head != kNone) {
        SetNext(Tail(list), gFreeHandle);
        gFreeHandle = list->head;
        list->head = kNone;
        list->tail |= 0xfffe;
    }
    list->tail &= ~1;
}

// 0x080511e4
void DestroyList(ObjectList* list) { ClearList(list); }

// 0x080513c0: put obj at the front. There is no check for running out of
// slots.
void ListAdd(ObjectList* list, void* obj) {
    const u32 h = gFreeHandle;
    gFreeHandle = u16(Next(h));
    if (list->head == kNone) {
        list->head = u16(h);
        SetTail(list, h);
        SetNext(h, kNone);
    } else {
        SetNext(h, list->head);
        list->head = u16(h);
    }
    gHandleLinks[h] &= ~1u;
    gHandleObjects[h] = obj;
}

// 0x0805145c: mark obj's slot removed; the walk in progress skips it and
// PurgeList frees it when the walk ends. (The ROM marks a slot past the end
// of the table when obj is not in the list.)
void ListRemoveLater(ObjectList* list, void* obj) {  // 0x0805145c
    const u32 h = Find(list, obj, nullptr);
    if (h == kNone) return;
    gHandleLinks[h] |= 1;
    list->tail |= 1;
}

// 0x080515f4 (likewise unchecked in the ROM when obj is missing).
void ListRemoveNow(ObjectList* list, void* obj) {  // 0x080515f4
    u32 prev = kNone;
    const u32 h = Find(list, obj, &prev);
    if (h == kNone) return;
    Unlink(list, prev, h);
}

// 0x080516c0: free the slots marked by ListRemoveLater.
void PurgeList(ObjectList* list) {  // 0x080516c0
    if (!(list->tail & 1)) return;
    u32 prev = kNone;
    for (u32 h = list->head; h != kNone;) {
        const u32 next = Next(h);
        if (Removed(h)) Unlink(list, prev, h);
        else prev = h;
        h = next;
    }
    list->tail &= ~1;
}

// ------------------------------------------------------------------ iterators
// An explicit iterator over a list (never used: every caller inlines the
// walk in ObjectList::ForEach). It skips removed slots.
struct ListIterator {
    void* current;  // +0x00
    u16 handle;     // +0x04: slot << 1
};

namespace {
// Move to the first slot at or after it->handle that is not removed; true at
// the end.
bool SettleIterator(ListIterator* it) {
    u32 h = it->handle >> 1;
    while (h != kNone && Removed(h)) {
        h = Next(h);
        it->handle = u16((it->handle & 1) | (h << 1));
    }
    if (h == kNone) return true;
    it->current = gHandleObjects[h];
    return false;
}
}  // namespace

// 0x0805180c: true if the list is empty.
bool ListBegin(const ObjectList* list, ListIterator* it) {
    it->handle = u16((it->handle & 1) | (list->head << 1));
    return SettleIterator(it);
}

// 0x08051780: true when the walk is over.
bool ListNext(ListIterator* it) {
    it->handle = u16((it->handle & 1) | (Next(it->handle >> 1) << 1));
    return SettleIterator(it);
}

// 0x080518cc
bool ListAtEnd(const ListIterator* it) { return (it->handle >> 1) == kNone; }

// 0x08051244
bool ListContains(const ObjectList* list, const void* obj) {
    ListIterator it{};
    for (bool done = ListBegin(list, &it); !done; done = ListNext(&it))
        if (it.current == obj) return true;
    return false;
}

}  // namespace game
