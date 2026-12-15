// The end of the code, 0x0806954c..0x0806a038: the out-of-line copies of
// small inline functions that g++ 2.95 put after everything else. They
// belong to classes all over the game. A function whose class already
// defines it inline in a header is tagged there with this address. These
// are the rest: helpers that are only declared in the headers, and copies
// whose class is not modelled.
#include "game/display.hpp"
#include "game/engine.hpp"
#include "game/physics.hpp"
#include "game/side_scrolling_creature.hpp"
#include "game/sound.hpp"

namespace game {

// ---------------------------------------------------------------------------
// ByteStack (the menu's page history).

ByteStack::ByteStack() { top = -1; }                   // 0x08069988
bool ByteStack::Empty() const { return top == -1; }     // 0x0806954c
bool ByteStack::Full() const { return top > 14; }       // 0x08069990
s32 ByteStack::Size() const { return top + 1; }         // 0x08069584

void ByteStack::Top(u8* out) const {  // 0x08069564
    if (!Empty()) *out = items[top];
}

void ByteStack::Push(const u8* value) {  // 0x080699a4
    if (!Full()) items[++top] = *value;
}

void ByteStack::Pop() {  // 0x080699c8
    if (!Empty()) --top;
}

// ---------------------------------------------------------------------------
// 24.8 vectors.

Fixed VectorLengthSquared(const Entity::Position* v) {  // 0x0806958c
    s64 xx = s64(v->x) * v->x;
    s64 yy = s64(v->y) * v->y;
    return Fixed(yy >> 8) + Fixed(xx >> 8);
}

// sound.cpp's name for the same function.
Fixed LengthSquared(const Entity::Position& v) { return VectorLengthSquared(&v); }

Fixed VectorLength(const Entity::Position* v) {  // 0x08069a18
    s64 xx = s64(v->x) * v->x;
    s64 yy = s64(v->y) * v->y;
    return SqrtFixed(u32((Fixed(yy >> 8) + Fixed(xx >> 8) + 0x80) >> 8));
}

// The direction kept, the length set to 0x100 (1.0).
void NormalizeVector(Entity::Position* v) {  // 0x080699ec
    u8 angle = ArcTan2(v->y, v->x);
    v->x = Cos(angle) >> 7;
    v->y = Sin(angle) >> 7;
}

void ClearStep(Entity::Position* p) {  // 0x0806a020
    p->x = 0;
    p->y = 0;
}

// ---------------------------------------------------------------------------
// Collision.

// The collision manager's frame handler: the boxes are rebuilt every frame.
void ClearCollisionBoxes() {  // 0x080695d4 (through 0x080695f0 and 0x080695fc)
    gCollision->boxCount = 0;
}

// One hit box's reset: +0x12 = 0xffff (the manager's constructor does it to
// all 512).
void ResetHitBox(HitBox* box) {  // 0x080695e4
    box->unknown_12[0] = 0xff;
    box->unknown_12[1] = 0xff;
}

namespace {
// The handlers' members are g++ 2.95 pointers to member functions: a delta
// for `this` (0) and a virtual slot index, 1-based. The two the game uses are
// called directly here, as this build's vtables have another layout:
//   0x1c: slot 26, SideScrollingObject::OnTouch
//   0x20: slot 30, SideScrollingCreature::OnTouchTrigger
void CallMember(Entity* self, HitBox* mine, Entity* other, HitBox* theirs,
                const CollisionClass::Handler* handler) {
    if (!handler) return;
    const u32 index = u16(handler->member[0] >> 16);
    if (index == 0x1c) {
        static_cast<SideScrollingObject*>(self)->OnTouch(mine, static_cast<SideScrollingCreature*>(other), theirs);
    } else if (index == 0x20) {
        static_cast<SideScrollingCreature*>(self)->OnTouchTrigger(mine, other, theirs);
    }
}
}  // namespace

// The three are the same code, one per handler the side-scrolling screen
// installs.
void CollisionThunkA(Entity* self, HitBox* mine, Entity* other, HitBox* theirs,
                     const CollisionClass::Handler* handler) {  // 0x08069d94
    CallMember(self, mine, other, theirs, handler);
}
void CollisionThunkB(Entity* self, HitBox* mine, Entity* other, HitBox* theirs,
                     const CollisionClass::Handler* handler) {  // 0x08069df8
    CallMember(self, mine, other, theirs, handler);
}
void CollisionThunkC(Entity* self, HitBox* mine, Entity* other, HitBox* theirs,
                     const CollisionClass::Handler* handler) {  // 0x08069e5c
    CallMember(self, mine, other, theirs, handler);
}

// ---------------------------------------------------------------------------
// Display and sound.

// A layer's scroll, 24.8: the pixel halfword and the fraction byte of its
// state, stored unaligned.
Fixed BackgroundLayer::ScrollX() const {  // 0x08069610
    const u8* s = static_cast<const u8*>(state_);
    return Fixed(*reinterpret_cast<const u16*>(s + 0x1a) << 8 | s[0x19]);
}

Fixed BackgroundLayer::ScrollY() const {  // 0x08069604
    const u8* s = static_cast<const u8*>(state_);
    return Fixed(*reinterpret_cast<const u16*>(s + 0x1e) << 8 | s[0x1d]);
}

void MusicPlayer::Stop() {  // 0x08069800
    if (MusicFadeRunning()) {
        CancelMusicFadeNow();
        playing = 0;
        fading = 0;
    }
}

// Start-up's wrappers of the driver (src/game/boot.cpp).
u8 SoundMusicVolume() { return DriverMusicVolume(); }  // 0x08069aac
u8 SoundMasterVolume() { return MasterVolume(); }      // 0x08069abc

// The VRAM block allocator (0x0300003c).
extern u8 gVramAllocator[];
void* VramAllocator() { return gVramAllocator; }  // 0x08069acc

// ---------------------------------------------------------------------------
// Copies whose class is not modelled.

// The level's bucket walk (Level::SpawnCell and RemoveFromGrid): done when
// there is no link to follow.
struct GridWalk {
    u32 unused;
    u16* link;  // +0x04
    bool Done() const { return link == nullptr; }
};
bool GridWalkDone(const GridWalk* walk) { return walk->Done(); }  // 0x080698b0

// The state machine inside PlayerJump (vtable 0x02004aa4): its one virtual
// slot returns the word at +0x30 (the owner).
void* StateMachineOwner(const void* machine) {  // 0x08069ec0
    return *reinterpret_cast<void* const*>(static_cast<const u8*>(machine) + 0x30);
}

// WeakLink (physics.hpp) is a real class in the ROM: a handle-list node, a
// vptr at +4 and the target at +8. Each user's copy has its own vtable:
// slot 0 clears the target when it is killed, slot 1 does nothing, slot 2 is
// the destructor, which takes the node out of the target's child list (later,
// if the list is being walked).
struct WeakLinkObject {
    u8 node[4];
    const void* vptr;  // +0x04
    Entity* target;    // +0x08
};

void WeakLinkTargetKilled(WeakLinkObject* link) { link->target = nullptr; }  // 0x080698d4 (camera)
void WeakLinkTargetKilledMap(WeakLinkObject* link) { link->target = nullptr; }  // 0x080699e4 (map cursor)
void WeakLinkTargetKilledGauge(WeakLinkObject* link) { link->target = nullptr; }  // 0x08069cf8
void WeakLinkTargetKilledCreature(WeakLinkObject* link) { link->target = nullptr; }  // 0x08069d44
void WeakLinkNothing(WeakLinkObject*) {}  // 0x0806993c (shared by all four)

namespace {
void DestroyWeakLink(WeakLinkObject* link, const void* vtable, u32 flags) {
    link->vptr = vtable;
    if (Entity* e = link->target) {
        ObjectList* children = &e->children();
        if (children->lock == 0) {
            ListRemoveNow(children, link);
        } else {
            ListRemoveLater(children, link);
        }
    }
    if (flags & 1) operator delete(link);
}
}  // namespace

void DestroyCameraWeakLink(WeakLinkObject* link, u32 flags) {  // 0x080698dc
    DestroyWeakLink(link, reinterpret_cast<const void*>(0x0200077c), flags);
}
void DestroyMapWeakLink(WeakLinkObject* link, u32 flags) {  // 0x08069a68
    DestroyWeakLink(link, reinterpret_cast<const void*>(0x02000e00), flags);
}
void DestroyGaugeWeakLink(WeakLinkObject* link, u32 flags) {  // 0x08069d00
    DestroyWeakLink(link, reinterpret_cast<const void*>(0x02003354), flags);
}
void DestroyCreatureWeakLink(WeakLinkObject* link, u32 flags) {  // 0x08069d4c
    DestroyWeakLink(link, reinterpret_cast<const void*>(0x02003db8), flags);
}

// Camera targets (world.hpp). The base destructor is 0x080007b0.
void DestroyCameraTarget(void* target, u32 flags);  // 0x080007b0
void DestroyCameraOffsetTarget(void* target, u32 flags) {  // 0x080696a8
    DestroyCameraTarget(target, flags);
}
void DestroyEntityCameraTarget(u8* target, u32 flags) {  // 0x08069920: the link at +4 first
    DestroyCameraWeakLink(reinterpret_cast<WeakLinkObject*>(target + 4), 2);
    DestroyCameraTarget(target, flags);
}
void DestroyOtherCameraTarget(void* target, u32 flags) {  // 0x08069940 (vtable 0x020007a4)
    DestroyCameraTarget(target, flags);
}

// The destructor of a class derived from Eeprom (vtable 0x02000128), and of
// the credits' BackgroundPicture (vtable 0x02000ba0): each only runs its
// base's.
void DestroyEepromBase(void* eeprom, u32 flags);              // 0x0805fc18
void DestroyEepromSubclass(void* eeprom, u32 flags) {          // 0x080696cc
    DestroyEepromBase(eeprom, flags);
}
void DestroyBackgroundPictureBase(void* picture, u32 flags);  // 0x0805be48
void DestroyCreditsPicture(void* picture, u32 flags) {        // 0x0806997c
    DestroyBackgroundPictureBase(picture, flags);
}

// Empty or constant virtual slots:
//  - the side-scrolling damageable classes' defaults (vtables 0x02000150,
//    0x020039d4, 0x02003c18, 0x02003de0): two answer 0 and one does nothing;
//  - the credits picture's extra slot (vtable 0x02000ba0);
//  - four slots of the engine vtable at 0x02005e14 (between Sprite's and
//    PictureScreen's), which no converted class uses.
s32 DamageableSlotZeroA() { return 0; }  // 0x08069710
s32 DamageableSlotZeroB() { return 0; }  // 0x08069714
void DamageableSlotNothing() {}          // 0x08069718
void CreditsPictureSlot() {}             // 0x08069978
void EngineSlot6() {}                    // 0x0806a028
void EngineSlot5() {}                    // 0x0806a02c
void EngineSlot4() {}                    // 0x0806a030
void EngineSlot3() {}                    // 0x0806a034

// The base destructors the copies above end in: each only frees the object
// when asked to (bit 0 of the flags).
void DestroyCameraTarget(void* target, u32 flags) {  // 0x080007b0
    if (flags & 1) operator delete(target);
}
void DestroyEepromBase(void* eeprom, u32 flags) {  // 0x0805fc18
    if (flags & 1) operator delete(eeprom);
}
void DestroyBackgroundPictureBase(void* picture, u32 flags) {  // 0x0805be48
    if (flags & 1) operator delete(picture);
}

// 0x0805fbdc: the VRAM allocator object only forwards to the handle tables.
void InitVramAllocator(void*, u32 blocks) { CreateHandleTables(blocks); }
u8 gVramAllocator[4];  // 0x0300003c
}  // namespace game
