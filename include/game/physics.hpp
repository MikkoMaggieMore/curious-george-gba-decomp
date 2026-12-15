// The side-scrolling levels' physics bodies and hit boxes, and the small
// helper objects SideScrollingCreature is built from. Only what the
// hand-converted classes use is modelled.
#pragma once
#include "game/engine.hpp"

namespace game {

void NormalizeVector(Entity::Position* v);           // 0x080699ec: to length 0x100
Fixed VectorLength(const Entity::Position* v);         // 0x08069a18
Fixed VectorLengthSquared(const Entity::Position* v);  // 0x0806958c (24.8)

// A physics body (0x20 bytes, from the world's pool) in the physics world at
// 0x03002020: a box moved each frame by its velocity, stopped by the map's
// collision tiles, the level's edges and other bodies.
struct Body {
    Fixed x, y;        // +0x00 top left
    s16 vx, vy;        // +0x08 8.8 pixels per frame
    u8  width;         // +0x0c pixels
    u8  height;        // +0x0d
    u16 flags;         // +0x0e bits 0-1 layer; see below
    s32 mass;          // +0x10 how hard it pushes (0x10000 the player); kImmovable
    s32 carryVx;       // +0x14 velocity of the body it stands on (0 if none)
    s32 carryVy;       // +0x18
    Body* standingOn;  // +0x1c during the world's update

    static constexpr s32 kImmovable = 0x40000000;
    // Flag bits (the ROM keeps the low two bits and shifts the rest).
    static constexpr u16 kContactMask = 0xf << 2;  // blocked this frame:
    static constexpr u16 kBlockedLeft = 1u << 2;
    static constexpr u16 kBlockedRight = 1u << 3;
    static constexpr u16 kBlockedUp = 1u << 4;
    static constexpr u16 kOnGround = 1u << 5;
    static constexpr u16 kHitsBodies = 1u << 6;    // collides with kSolid bodies
    static constexpr u16 kSolid = 1u << 7;         // other bodies collide with it
    static constexpr u16 kGhost = 1u << 8;         // moves without colliding at all
    static constexpr u16 kLevelBounds = 1u << 9;   // stopped by the level bounds (else the map's size)
    static constexpr u16 kHitLevelEdge = 1u << 10; // this frame
    static constexpr u16 kPaused = 1u << 11;       // not moved by the world (owner paused)
    static constexpr u16 kNoLevelEdge = 1u << 12;  // may leave the level
    static constexpr u16 kDefault = 1u << 13 | kLevelBounds | kSolid | kHitsBodies;  // (bit 13 not recovered)
    u8 layer() const { return flags & 3; }
};

// Where a moving body hits something during a sweep (0x24 bytes).
struct SweepHit {
    enum Side : u32 { kUp = 0, kRight = 1, kDown = 2, kLeft = 3 };
    enum Kind : u8 { kTile = 1, kBody = 2, kLevelEdge = 3 };
    s32 t = 0x10000;   // +0x00 fraction of the move done, 16.16
    s32 x, y;          // +0x04 where the body stops (top left, 16.16)
    s32 slideX, slideY;  // +0x0c velocity left along the surface (16.16)
    u8 hit = 0;        // +0x14
    u32 side = 0;      // +0x18 which way the body was going (the tile's type for tiles)
    u8 kind = 0;       // +0x1c
    Body* other = nullptr;  // +0x20 for kBody
};

// A collision edge: a tile's surface, or a body's side (16.16).
struct Segment {
    s32 x, y;     // start
    s32 dx, dy;   // to the end
    s32 slope;    // dy/dx for sloped tiles (16.16)
};
// 0x08027e78: the collision segment of map cell (cellX, cellY) (8 x 8 pixels)
// that faces a body moving to `side`, if the cell has one.
struct TileQuery {
    u8 side;            // SweepHit::Side
    const Body* body;   // its layer picks the map
    bool Find(Segment* out, u32* type, s32 cellX, s32 cellY) const;
};

class PhysicsWorld {
 public:
    static void Create();   // 0x08005ac0
    static void Destroy();  // 0x08005b00
    PhysicsWorld();         // 0x08005a9c
    ~PhysicsWorld();        // 0x08005adc
    // 0x08005b20: a body with its top left at (x, y) (24.8) in a layer; null
    // when the pool (64 bodies) is full.
    Body* CreateBody(Fixed x, Fixed y, u8 width, u8 height, u8 layer);
    void DestroyBody(Body* body);  // 0x08005ba0
    // 0x08006e30, each frame: move every body that is not paused by its
    // velocity plus what carries it, and work out what carries it next.
    void Update();
    // 0x08006a98: move a body by (dx, dy) (8.8) now, pushing what is in the way.
    // keepFlag makes it immovable meanwhile (else massless). True if nothing
    // stopped it; if something did, it does not move.
    bool MoveBody(Body* body, s16 dx, s16 dy, bool keepFlag);
    // 0x08007164: grow / move a body to a new box if there is room; false if not.
    bool ResizeBody(Body* body, Fixed x, Fixed y, s32 width, s32 height);

 private:
    struct Move;  // a moving edge and a segment (0x2c bytes)
    void Step(Body* body, bool pushed);                    // 0x08006c80
    void Contact(SweepHit* hit, Body* body, Body* other, s32 t, bool transfer);  // 0x08006b28
    void SweepDown(Body* body, SweepHit* hit, s32 t);      // 0x08005f14
    void SweepUp(Body* body, SweepHit* hit, s32 t);        // 0x08006204
    void SweepRight(Body* body, SweepHit* hit, s32 t);     // 0x080064dc
    void SweepLeft(Body* body, SweepHit* hit, s32 t);      // 0x080067c8
    bool Intersect(const Move* m, SweepHit* hit);          // 0x08005ea8
    bool IntersectSloped(const Move* m, SweepHit* hit);    // 0x08005c08
    void Slide(const Body* body, SweepHit* hit, const Segment* s);  // 0x08005ee8
    bool FitWidth(Body* body, Fixed x, s16 width);         // 0x08006f50
    bool FitHeight(Body* body, Fixed y, s16 height);       // 0x0800705c

    void* pool_;         // +0x000 32-byte blocks
    Body* bodies_[64];   // +0x004
    s32 count_ = 0;      // +0x104
};
extern PhysicsWorld* gPhysics;  // 0x03002020

// A hit box for this frame (0x50 bytes), in the collision manager's table.
struct HitBox {
    s16 left, top, right, bottom;  // +0x00 screen-space pixels
    u8  unknown_08[9];
    u8  typeBits;                  // +0x11 low 6 bits: type (0 body, 1 attack)
    u8  unknown_12[0x32];
    Entity* owner;                 // +0x44
    const struct CollisionClass* cls;  // +0x48 what the owner is, for the handler table
    u8  unknown_4c[4];
    u8 type() const { return typeBits & 0x3f; }
};

// What kind of thing owns a hit box (0x34 bytes, inside the collision
// manager). When two boxes of different owners overlap, each owner's class
// is asked for its handler for the other's class id. The handler is a
// pointer to member (8 bytes) and a thunk that calls it.
struct CollisionClass {
    struct Handler {
        u32 member[2];  // the pointer to member (0x1c0000 / 0x200000, 4: inferred slots)
        // 0x08069d94 / 0x08069df8 / 0x08069e5c: the three identical thunks the
        // side-scrolling screen installs; each calls the member if set. The
        // handler itself is passed last (the thunk reads its member).
        void (*call)(Entity* self, HitBox* mine, Entity* other, HitBox* theirs,
                     const Handler* handler);  // null: ignore
    };
    u32 id;               // +0x00 index into the other classes' handler tables
    Handler handlers[4];  // +0x04
};

// The collision manager at 0x03001fa4 (0x808 bytes): up to four collision
// classes, and the hit boxes rebuilt every frame, sorted into seven lists by
// type (0 bodies, 1 attacks, 3 and 4 platforms and pickups, 6 triggers;
// meanings of 2 and 5 not recovered). The add is inlined by its users.
struct CollisionManager {
    CollisionManager();   // 0x08000114
    ~CollisionManager();  // 0x08000238
    static void Create();   // 0x08000268: also hooks Clear into the frame (0x08060f7c)
    static void Destroy();  // 0x08000298

    // 0x080003dc: test the lists against each other, then (0x080002c4)
    // empty them for the next frame.
    void Resolve();
    void EndFrame();  // 0x080002c4
    // 0x0806xxxx inline in the game init: make a class (once) and keep a
    // pointer to the variable holding it, which the destructor clears.
    CollisionClass* RegisterClass(CollisionClass** slot);

    s32 classCount;              // +0x00
    CollisionClass** slots[4];   // +0x04 the variables that hold each class
    CollisionClass classes[4];   // +0x14
    HitBox* boxes;      // +0xe4 512 of them
    s32 boxCount;       // +0xe8
    struct TypeList {
        u8 index[0x100];
        u8 count;
        u8 pad[3];
    } byType[7];        // +0xec

    HitBox* NewBox() { return &boxes[boxCount]; }
    void Commit(Entity* owner, u8 type, const CollisionClass* cls = kCreatureTag) {
        HitBox& b = boxes[boxCount];
        b.typeBits = u8((b.typeBits & 0xc0) | (type & 0x3f));
        b.owner = owner;
        b.cls = cls;
        TypeList& l = byType[b.type()];
        l.index[l.count++] = u8(boxCount);
        ++boxCount;
    }
    static CollisionClass* kCreatureTag;  // 0x02003b74: creatures
    static CollisionClass* kPlatformTag;  // 0x020042a8: platforms and pickups

    // The add as TriggerBox::Update does it: a box in list `type` whose owner's
    // OnCollision (slot 26) runs when something overlaps it.
    void AddBox(s16 left, s16 top, s16 right, s16 bottom, u8 type, Entity* owner);

 private:
    void TestPair(HitBox* a, HitBox* b);  // 0x08000670
    void TestAgainst(HitBox* a, const TypeList& list, s32 from = 0);
    // 0x08000780: run a's handler for b's class, if it has one.
    static void Dispatch(HitBox* a, HitBox* b);
    void ClearSlots();  // 0x08000704 (the class-registry part of the destructor)
};
extern CollisionManager* gCollision;  // 0x03001fa4
// A third collision class (0x02002b80) the side-scrolling screen registers;
// the converted classes do not commit boxes with it.
extern CollisionClass* gCollisionClass2b80;
void CollisionThunkA(Entity*, HitBox*, Entity*, HitBox*, const CollisionClass::Handler*);  // 0x08069d94
void CollisionThunkB(Entity*, HitBox*, Entity*, HitBox*, const CollisionClass::Handler*);  // 0x08069df8
void CollisionThunkC(Entity*, HitBox*, Entity*, HitBox*, const CollisionClass::Handler*);  // 0x08069e5c

// Hit points (0x10 bytes, vtable 0x02005a74; 0x080528a4 builds it).
// The methods are in src/engine/health.cpp.
class Health {
 public:
    explicit Health(s32 max) : hp(max), max(max) {}
    virtual s32 Slot0() const { return 0; }  // slot 0 0x080529d8
    // slot 1: the base (0x080529d0) answers {0, 0}.
    virtual Entity::Position OwnerPosition() const { return Entity::Position(); }
    virtual ~Health() {}                     // slot 2 0x080528c4
    void SetMax(s32 m);                      // 0x080528e4
    void Heal(s32 n);                        // 0x080528e8
    void Hurt(s32 n);                        // 0x08052920
    void Set(s32 n);                         // 0x08052958
    void SetFlag1(bool on);                  // 0x0805298c (flag bit 1, meaning unknown)
    bool Flag1() const;                      // 0x080529a4
    void SetDead(bool on);                   // 0x080529ac (flag bit 0)
    bool Dead() const;                       // 0x080529c0
    s32  Max() const;                        // 0x080529c8
    s32  Value() const;                      // 0x080529cc
    s32 hp;         // +0x00
    s32 max;        // +0x04
    u8  flags = 0;  // +0x08 bit 0 cleared while hp > 0 after a hit
};

// What hurts: other objects ask an attacker how much damage it does to a
// Health (vtable 0x02003dd8; slot 1 0x08069d90 by default).
class Attacker {
 public:
    virtual void Slot0() {}
    virtual s32 DamageTo(Health* target) { (void)target; return 0; }  // slot 1
};

// Attackers of the classes that deal damage. In the ROM those classes install
// their own vtable for the creature's Attacker part; here they point the
// creature's activeAttacker_ at one of these.
class FixedAttacker : public Attacker {  // a fixed amount (24.8 hit points)
 public:
    explicit FixedAttacker(s32 amount) : amount_(amount) {}
    s32 DamageTo(Health*) override { return amount_; }
 private:
    s32 amount_;
};
class VariableAttacker : public Attacker {  // whatever a field of the owner holds
 public:
    explicit VariableAttacker(const s32* amount) : amount_(amount) {}
    s32 DamageTo(Health*) override { return *amount_; }
 private:
    const s32* amount_;
};

// A weak link to an entity: it sits in the target's child list, and the
// target clears it when it is destroyed. A real class in the ROM (each user
// has its own vtable, all alike: 0x0200077c camera, 0x02000e00 map cursor,
// 0x02003354 gauge, 0x02003db8 creature): slot 0 clears the target, slot 1
// does nothing, the destructor takes the link out of the target's list.
class WeakLink : public KillListener {
 public:
    WeakLink() = default;
    WeakLink(const WeakLink&) = delete;
    WeakLink& operator=(const WeakLink&) = delete;
    ~WeakLink() override {  // 0x08069d4c
        if (target) ListRemove(&target->children(), static_cast<KillListener*>(this));
    }
    void OnDestroyed(Entity*) override { target = nullptr; }  // 0x08069d44
    void OnKilled(Entity*) override {}                        // 0x0806993c
    void Set(Entity* e) {
        if (target) ListRemove(&target->children(), static_cast<KillListener*>(this));
        target = e;
        if (e) ListAdd(&e->children(), static_cast<KillListener*>(this));
    }
    Entity* target = nullptr;
};

}  // namespace game
