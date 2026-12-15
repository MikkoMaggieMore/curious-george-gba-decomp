// The collision manager (0x03001fa4): hit boxes registered each frame, tested
// pairwise once per frame. Hand-converted from the ROM (0x08000114..0x080007b0).
#include "game/physics.hpp"
#include "game/player_interface.hpp"
#include "game/world.hpp"

namespace game {

namespace {
// Debug counters (0x03001fa8..0x03001fb8): last frame's box count, pairs
// tested and pairs that overlapped.
u32 gLastBoxCount;
u32 gPairsTested;
u32 gPairsTouched;
u32 gUnknownCounter;
}  // namespace

// classCount = 0 is the class registry's constructor (0x080006fc).
CollisionManager::CollisionManager() : classCount(0) {
    boxCount = 0;
    for (TypeList& l : byType) l.count = 0;
    boxes = static_cast<HitBox*>(TrackedAlloc(sizeof(HitBox) * 0x200));
    for (s32 i = 0; i < 0x200; ++i) *reinterpret_cast<u16*>(boxes[i].unknown_12) = 0xffff;  // +0x12
}

CollisionManager::~CollisionManager() {
    operator delete(boxes);
    boxes = nullptr;
    ClearSlots();
}

// The variables that hold the classes point into this object: clear them
// (0x08000704, the registry's destructor).
void CollisionManager::ClearSlots() {
    for (s32 i = 0; i < classCount; ++i) {
        *slots[i] = nullptr;
        slots[i] = nullptr;
    }
    classCount = 0;
}

CollisionClass* CollisionManager::RegisterClass(CollisionClass** slot) {
    if (*slot) return *slot;
    CollisionClass* c = &classes[classCount];
    c->id = u32(classCount);
    for (CollisionClass::Handler& h : c->handlers) h.call = nullptr;
    slots[classCount++] = slot;
    *slot = c;
    return c;
}

void CollisionManager::Create() {
    gCollision = new CollisionManager;
    AddInterruptHandler(&ClearCollisionBoxes, 4, 0);
}

void CollisionManager::Destroy() {
    RemoveInterruptHandler(&ClearCollisionBoxes);
    delete gCollision;
    gCollision = nullptr;
}

void CollisionManager::EndFrame() {
    gPairsTested = 0;
    gPairsTouched = 0;
    gUnknownCounter = 0;
    Resolve();
    gLastBoxCount = u32(boxCount);
    boxCount = 0;
    for (TypeList& l : byType) l.count = 0;
}

void CollisionManager::TestAgainst(HitBox* a, const TypeList& list, s32 from) {
    for (s32 i = from; i < list.count; ++i) TestPair(a, &boxes[list.index[i]]);
}

// Attacks hit bodies; the player's body meets platforms (3), every other
// body, pickups (4) and triggers (6). Other bodies only meet each other,
// and pickups in one level (resource 0x33).
void CollisionManager::Resolve() {
    const u8 level = LevelResource(gSession->level);
    const TypeList& bodies = byType[0];
    for (s32 i = 0; i < byType[1].count; ++i) TestAgainst(&boxes[byType[1].index[i]], bodies);
    for (s32 i = 0; i < bodies.count; ++i) {
        HitBox* body = &boxes[bodies.index[i]];
        if (body->owner == gPlayerInterface->Self()) {
            TestAgainst(body, byType[3]);
            TestAgainst(body, bodies, i + 1);
            TestAgainst(body, byType[4]);
            TestAgainst(body, byType[6]);
        } else {
            TestAgainst(body, bodies, i + 1);
            if (level == 0x33) TestAgainst(body, byType[4]);
        }
    }
}

void CollisionManager::TestPair(HitBox* a, HitBox* b) {
    ++gPairsTested;
    if (a->owner == b->owner) return;
    if (a->left >= b->right || a->right <= b->left) return;
    if (a->top >= b->bottom || a->bottom <= b->top) return;
    ++gPairsTouched;
    Dispatch(a, b);
    Dispatch(b, a);
}

void CollisionManager::Dispatch(HitBox* a, HitBox* b) {
    const CollisionClass::Handler& h = a->cls->handlers[b->cls->id];
    if (h.call) h.call(a->owner, a, b->owner, b, &h);
}

CollisionManager* gCollision = nullptr;  // 0x03001fa4
CollisionClass* CollisionManager::kCreatureTag = nullptr;  // 0x02003b74
CollisionClass* CollisionManager::kPlatformTag = nullptr;  // 0x020042a8

// TriggerBox::Update's inlined add (0x080253c0): a box in list `type`, of
// the trigger class (0x02002b80).
void CollisionManager::AddBox(s16 left, s16 top, s16 right, s16 bottom, u8 type, Entity* owner) {
    HitBox* b = NewBox();
    b->left = left;
    b->top = top;
    b->right = right;
    b->bottom = bottom;
    Commit(owner, type, gCollisionClass2b80);
}
}  // namespace game
