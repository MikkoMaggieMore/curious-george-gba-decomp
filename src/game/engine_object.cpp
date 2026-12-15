// EngineObject, EngineListObject and Entity, hand-converted from the ROM.
#include "game/engine.hpp"

namespace game {

// The object registry and the update lists are in src/engine/object_lists.cpp.
extern u8 gEntityDebugMenuState;                  // 0x03002118

// ---------------------------------------------------------------- EngineObject

EngineObject::EngineObject() {
    ListAdd(ObjectRegistry::Instance(), this);
}

// 0x08069670
void EngineObject::Pause() {
    if (pauseCount_ == 0) OnPause();
    ++pauseCount_;
}

// 0x08069648
void EngineObject::Resume() {
    if (pauseCount_ == 0 || --pauseCount_ == 0) OnResume();
}

// 0x08069f1c
EngineObject::~EngineObject() {
    ListRemove(ObjectRegistry::Instance(), this);
}

// ---------------------------------------------------------------- EngineListObject

// 0x080529dc
EngineListObject::EngineListObject(u8 priority) : priority_(priority) {
    InitList(&children_);
    UpdateList* lists = gUpdateLists;
    UpdateList::Node* node = lists->freeNodes;
    lists->freeNodes = node->next;
    node->object = this;
    lists->Insert(node);
}

// 0x08052a50
EngineListObject::~EngineListObject() {
    DetachFromParent(this);
    DestroyList(&children_);
}

// 0x08052fac: the default state name (a string in .rodata at 0x083daa88).
const char* EngineListObject::GetStateName() const {
    return "";
}

// 0x08052b1c
void EngineListObject::DebugMenu() {
    if (DebugMenuChoice("Entity Options:", &gEntityDebugMenuState, 2) == 1) Kill();
}

// 0x08052ad0
void EngineListObject::Kill() {
    if (dead_) return;
    UpdateList* lists = gUpdateLists;
    UpdateList::Node* node = lists->Unlink(this);
    node->next = lists->killed;
    lists->killed = node;
    KillChildren(this);
    OnKilled();
    dead_ = 1;
    active_ = 0;
}

// ---------------------------------------------------------------- Entity

const char* const Entity::kTypeName = "Entity";

// 0x08053714
Entity::Entity(u16 type, Fixed x, Fixed y, u8 priority)
    : EngineListObject(priority), x_(x), y_(y), type_(type) {}

// 0x080536ac
Entity::~Entity() = default;

u8 gEntityDebugMenuState;  // 0x03002118
}  // namespace game
