// The object registry and the update list (0x08052b70..0x08053710): how the
// engine keeps track of its objects, runs their updates and deletes the ones
// that were killed. Hand-converted from the ROM.
#include "game/engine.hpp"
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------- children
// An object's child list holds KillListeners (a WeakLink, the level, ...).

// 0x08052b70: from EngineListObject's destructor.
void DetachFromParent(EngineListObject* obj) {  // 0x08052b70
    obj->children().ForEach([obj](void* child) {
        static_cast<KillListener*>(child)->OnDestroyed(reinterpret_cast<Entity*>(obj));
    });
}

// 0x08052d68: from Kill().
void KillChildren(EngineListObject* obj) {  // 0x08052d68
    obj->children().ForEach([obj](void* child) {
        static_cast<KillListener*>(child)->OnKilled(reinterpret_cast<Entity*>(obj));
    });
}

// 0x08052f64: a new priority also moves the object in the update list.
void EngineListObject::SetPriority(u8 p) {  // 0x08052f64
    priority_ = p;
    gUpdateLists->Reposition(this);
}

// ---------------------------------------------------------------- registry
namespace {
ObjectRegistry* gRegistry;  // 0x03002120
}

ObjectRegistry::ObjectRegistry() {  // 0x08052fbc
    lock = 0;
    InitList(this);  // 0x080511c0
}

// 0x08052fd4: made on first use (the first EngineObject's constructor).
ObjectRegistry* ObjectRegistry::Instance() {  // 0x08052fd4
    if (!gRegistry) gRegistry = new ObjectRegistry;
    return gRegistry;
}

void ObjectRegistry::PauseAll() {  // 0x08052ff8
    ForEach([](void* o) { static_cast<EngineObject*>(o)->Pause(); });
}
void ObjectRegistry::ResumeAll() {  // 0x080531f4
    ForEach([](void* o) { static_cast<EngineObject*>(o)->Resume(); });
}

// ---------------------------------------------------------------- update list
UpdateList* gUpdateLists;  // 0x020003c8

// 0x080533f0: all 0x140 nodes on the free list, in order.
UpdateList::UpdateList() {
    freeNodes = &nodes[0];
    active = nullptr;
    killed = nullptr;
    for (u32 i = 0; i < kNodes; ++i) {
        nodes[i].next = i + 1 < kNodes ? &nodes[i + 1] : nullptr;
        nodes[i].object = nullptr;
    }
}

// 0x08053450: every active, unpaused object's Update. The next node is read
// first, so an object may kill itself.
void UpdateList::UpdateAll() {
    for (Node* n = active; n;) {
        Node* next = n->next;
        EngineListObject* o = n->object;
        if (o->IsActive() && !o->IsPaused()) o->Update();
        n = next;
    }
}

// 0x08053494: delete the killed objects and give their nodes back. (The ROM
// calls the deleting destructor, which frees pool objects with PoolFree.)
void UpdateList::DeleteKilled() {
    while (Node* n = killed) {
        EngineListObject* o = n->object;
        killed = n->next;
        n->next = freeNodes;
        n->object = nullptr;
        freeNodes = n;
        if (o) {
            o->~EngineListObject();
            PoolFree(o);  // 0x08052abc
        }
    }
}

// 0x080534e4: copy up to max objects, in update order.
u32 UpdateList::Objects(EngineListObject** out, u32 max) const {
    u32 count = 0;
    for (Node* n = active; n && count < max; n = n->next) out[count++] = n->object;
    return count;
}

// 0x08053570: take obj's node out of the active list. If obj is not on it,
// the first node goes instead (the ROM does not check).
UpdateList::Node* UpdateList::Unlink(EngineListObject* obj) {
    Node** link = &active;
    for (Node* n = active; n; n = n->next) {
        if (n->object == obj) break;
        link = &n->next;
    }
    if (!*link) link = &active;
    Node* n = *link;
    *link = n->next;
    return n;
}

// 0x080535b4: after every node of the same or a lower priority.
void UpdateList::Insert(Node* node) {
    Node* prev = nullptr;
    for (Node* n = active; n; n = n->next) {
        if (n->object->Priority() > node->object->Priority()) break;
        prev = n;
    }
    Node*& link = prev ? prev->next : active;
    node->next = link;
    link = node;
}

void UpdateList::Reposition(EngineListObject* obj) { Insert(Unlink(obj)); }  // 0x08053610

// 0x08053628: objects of priority 0 (the boxes and menus) keep running.
void UpdateList::PauseAll() {
    for (Node* n = active; n;) {
        Node* next = n->next;
        if (n->object->Priority() != 0) n->object->Pause();
        n = next;
    }
}

// 0x08053664
void UpdateList::ResumeAll() {
    for (Node* n = active; n;) {
        Node* next = n->next;
        n->object->Resume();
        n = next;
    }
}

void PauseAllObjects() { gUpdateLists->PauseAll(); }  // 0x08053628
void ResumeAllObjects() { gUpdateLists->ResumeAll(); }  // 0x08053664
void FlushKilledObjects() { gUpdateLists->DeleteKilled(); }  // 0x08053494
void UpdateObjectsNow() { gUpdateLists->UpdateAll(); }  // 0x08053450

}  // namespace game
