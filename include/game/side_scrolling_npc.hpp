// SideScrollingNPC (0x0804bdec..0x0804d160, 0x16c bytes, factory entry "NPC"):
// a non-player character moved by a "brain" (one of four movement styles).
// It idles, walks and turns; walkers turn at walls, at turn-marker tiles and
// (on the ground) at cliffs. Its stamping animation shakes the camera when the
// player is near. Every NPC is kept in a list.
// Hand-converted from the ROM; see src/game/side_scrolling_npc.cpp.
#pragma once
#include "game/placed_timer.hpp"
#include "game/side_scrolling_creature.hpp"

namespace game {

class SideScrollingNPC;

struct NPCDef : PlacedObjectDef {
    u32 direction;   // +0x14 0 up, 1 up-right ... 6 left, 7 up-left
    u8  frozen;      // +0x18 starts not moving
    u8  pad19[3];
    u32 brain;       // +0x1c NPCBrainKind
    u32 palette;     // +0x20 index into a palette table (< 24 uses it)
    Fixed speed;     // +0x24 walking speed and acceleration (8.8 pixels per frame)
};

enum NPCBrainKind : u32 {
    kBrainGroundWalker = 0,   // walks on the ground; turns at walls, markers, cliffs
    kBrainWalker = 1,         // walks without gravity; turns at walls and markers
    kBrainWalkerCopy = 2,     // a duplicate class of kBrainWalker (same code)
    kBrainStander = 3,        // stands and faces a direction
    kBrainLooker = 4,         // stands; its idle/move animations are picked by direction
    // 5..14: no brain (none of these are used).
    kBrainDespawningWalker = 15,  // a walker that removes itself off screen after 3 seconds
    kBrainGroundWalker2 = 16,     // as kBrainGroundWalker, without the off-screen sleeping
};

// Unit vectors of the eight directions (0x030000a8, set by a static
// constructor at 0x0804d608), 8.8.
extern const Entity::Position kNPCDirections[8];

// Where the player is, from an NPC's point of view (0xc bytes, vtable
// 0x0200551c; made by 0x0804c73c).
class NPCSensor {
 public:
    virtual ~NPCSensor() {}                         // slot 0 0x0804d170
    void Attach(SideScrollingNPC* npc) { npc_ = npc; }  // 0x0804d190
    // slot 1 0x0804d1cc: the direction (0 up .. 4 down, 1-3 right, 5-7 left)
    // of the player, from the y of the unit vector towards it.
    virtual u8 DirectionToPlayer() const;
    u32 DistanceSquaredToPlayer() const;            // 0x0804d2c0 (pixels squared)
 private:
    static Entity::Position PlayerPosition();       // 0x0804d194
    SideScrollingNPC* npc_ = nullptr;  // +0x00
    u32 unused_04_ = 0;                // +0x04
};

// The movement brains (base 0x28 bytes; constructor 0x0804d324, vtable
// 0x02005534; in the ROM the vptr is at +0x24). The brain owns the body's
// speed: each frame it moves the speed towards target_ by accel_.
class NPCBrain {
 public:
    NPCBrain() = default;
    virtual ~NPCBrain() {}                                   // slot 0 0x0804d36c
    virtual void Attach(SideScrollingNPC* npc) {             // slot 1 0x0804d38c
        npc_ = npc;
        Stop();
    }
    virtual void Update();                                   // slot 2 0x0804d3a4
    virtual void Load(const u32* direction) { (void)direction; }  // slot 3 0x0804d690
    virtual void SetMode(u8 mode) { (void)mode; }            // slot 4 0x0804d694: 1 idle, 2 move, 3 turn
    // slot 5 0x0804d698: start walking towards p; true once there.
    virtual bool WalkToward(const Entity::Position& p) { (void)p; return false; }
    virtual void Turn(const u32* direction) { (void)direction; }  // slot 6 0x0804d69c
    virtual void OnMoveStart() {}                            // slot 7 0x0804d6a0
    virtual void OnIdleStart() { target_ = {0, 0}; }         // slot 8 0x0804d450
    virtual void SetVelocity(const Entity::Position& v);     // slot 9 0x0804d458
    virtual void MoveInDirection(const Fixed* speed);        // slot 10 0x0804d468
    virtual void Stop();                                     // slot 11 0x0804d4f4
    virtual bool CanTurn() const {                           // slot 12 0x0804d670
        return blockedRight_ || blockedLeft_;
    }
    virtual bool BlockedRight() const { return blockedRight_; }  // slot 13 0x0804d668
    virtual bool BlockedLeft() const { return blockedLeft_; }    // slot 14 0x0804d660

    u8 direction() const { return direction_; }

 protected:
    // 0x0804d6a4: sprite animation of a mode (1 idle, 2 move, 3 turn; 0 else).
    static u8 ModeAnimation(u8 mode) { return mode >= 1 && mode <= 3 ? mode : 0; }
    void FaceDirection(u32 direction);   // flips the sprite for 1-3 / 5-7
    bool TurnMarkerAhead() const;        // 0x0804d554: tile type 12 15 pixels ahead
    Body* body() const;
    Sprite* sprite() const;

    SideScrollingNPC* npc_ = nullptr;    // +0x00
    u8 direction_ = 6;                   // +0x04
    u8 mode_ = 0;                        // +0x05
    Entity::Position velocity_{};        // +0x08
    Entity::Position accel_{};           // +0x10
    Entity::Position target_{};          // +0x18
    bool blockedRight_ = false;          // +0x20
    bool blockedLeft_ = false;           // +0x21
};

// Kind 1 / 15 (0x2c bytes, 0x0804d6d0, vtable 0x020055b4). Kind 2 is an
// identical copy of this class (0x0804e668, vtable 0x0200585c).
class NPCWalkerBrain : public NPCBrain {
 public:
    void Attach(SideScrollingNPC* npc) override;             // 0x0804d6fc
    void Update() override { UpdateWalking(false); }         // 0x0804d728
    void Load(const u32* direction) override;                // 0x0804d7fc
    void SetMode(u8 mode) override;                          // 0x0804d864
    bool WalkToward(const Entity::Position& p) override;     // 0x0804d88c
    void Turn(const u32* direction) override {               // 0x0804d920
        direction_ = u8(*direction);
        OnMoveStart();
    }
    void OnMoveStart() override;                             // 0x0804d9a8
    void OnIdleStart() override { target_ = {0, 0}; }        // 0x0804d93c
    void Stop() override;                                    // 0x0804d944
    bool CanTurn() const override {                          // 0x0804d960
        return (direction_ == 2 && BlockedRight()) || (direction_ == 6 && BlockedLeft());
    }

 protected:
    // Stop and note which side blocked when touching a wall or a marker tile
    // (and, with checkCliff, an edge); then the base update.
    void UpdateWalking(bool checkCliff);
    bool CliffAhead() const;                                 // 0x0804eee8
    u32 unused_28_ = 0;                                      // +0x28
};
using NPCWalkerCopyBrain = NPCWalkerBrain;

// Kinds 0 / 16 (0x28 bytes, 0x0804eb7c, vtable 0x0200595c): a walker under
// gravity that also turns at cliffs.
class NPCGroundWalkerBrain : public NPCWalkerBrain {
 public:
    void Attach(SideScrollingNPC* npc) override;             // 0x0804eba8: keeps gravity
    void Update() override { UpdateWalking(true); }          // 0x0804ebc4
    void OnIdleStart() override;                             // 0x0804ede4: falls
    void Stop() override;                                    // 0x0804edf4
};

// Kind 3 (0x28 bytes, 0x0804e4dc, vtable 0x020057dc): stands under gravity
// facing its direction.
class NPCStanderBrain : public NPCBrain {
 public:
    void Attach(SideScrollingNPC* npc) override;             // 0x0804e508: gravity on
    void Update() override { NPCBrain::Update(); }           // 0x0804e528
    void Load(const u32* direction) override;                // 0x0804e534
    void SetMode(u8 mode) override;                          // 0x0804e59c (never stores the mode)
    bool WalkToward(const Entity::Position&) override {      // 0x0804e5c4
        OnIdleStart();
        return true;
    }
    void Turn(const u32*) override { OnIdleStart(); }        // 0x0804e5dc
    void OnMoveStart() override { OnIdleStart(); }           // 0x0804e628
    void OnIdleStart() override;                             // 0x0804e5f4
    void SetVelocity(const Entity::Position&) override { OnIdleStart(); }  // 0x0804e640
    void Stop() override;                                    // 0x0804e604
};

// Kind 4 (0x28 bytes, 0x0804e9d8, vtable 0x020058dc): a stander whose idle and
// move animations follow its direction (the sprite has one per direction).
class NPCLookerBrain : public NPCStanderBrain {
 public:
    void Load(const u32* direction) override {               // 0x0804ea30
        direction_ = u8(*direction);
        SetMode(mode_);
    }
    void SetMode(u8 mode) override;                          // 0x0804ea4c
};

class SideScrollingNPC : public SideScrollingCreature {
 public:
    GAME_CLASS(SideScrollingNPC, SideScrollingCreature)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0804be50
    // 0x0804bf00: allocate (0x16c bytes) and construct an NPC from a level-data
    // record, as the Spawner does (no saved state).
    static Entity* Spawn(Fixed x, Fixed y, u32 z, u32 id, const PlacedObjectDef* def);
    // 0x0804bf3c. Team 1, 10 hit points.
    SideScrollingNPC(Fixed x, Fixed y, u8 layer, const u8* savedState, u16 type, const PlacedObjectDef* def);
    ~SideScrollingNPC() override;                            // 0x0804c3a0
    const char* GetStateName() const override { return sm_.name(); }  // 0x0804d124
    void SaveState(u32* out) const override;                 // 0x0804be0c
    void HandleMessage(Entity* sender, u32 msg) override;    // 0x0804c42c
    void StepPhysics() override;                             // 0x0804c488
    void OnFrameEvent(const SpritePoint* ev) override;       // 0x0804cf50

    // The persistence interface: {u32 direction; u8 frozen; u8 flag; u8 starting}.
    static u32 SavedStateSize() { return 8; }                // 0x0804be38
    static void DefaultState(const PlacedObjectDef* def, u8* out);  // 0x0804be3c

    virtual void Freeze() { frozen_ = true; }                // slot 43 0x0804c5c0
    virtual void Unfreeze() { frozen_ = false; }             // slot 44 0x0804c5cc
    virtual void IdleState_Enter() {                         // slot 45 0x0804c760
        brain_->SetMode(1);
        brain_->OnIdleStart();
    }
    virtual void IdleState_Update();                         // slot 46 0x0804c794
    virtual void IdleState_Exit() {}                         // slot 47 0x0804c934
    virtual void MoveState_Enter();                          // slot 48 0x0804c938
    virtual void MoveState_Update();                         // slot 49 0x0804c984
    virtual void MoveState_Exit() { StopSound(&sound_); }    // slot 50 0x0804cb34
    virtual void TurnState_Enter() { brain_->SetMode(3); }   // slot 51 0x0804cb40
    virtual void TurnState_Update();                         // slot 52 0x0804cb60
    virtual void TurnState_Exit() {}                         // slot 53 0x0804ccf4
    virtual void vf36() {}                                   // slots 54-56: unused
    virtual void vf37() {}
    virtual void vf38() {}

    // The NPC list (0x030020e0..0x030020ec and the cursor at 0x030000a4).
    static SideScrollingNPC* First() { return sFirst; }
    SideScrollingNPC* Next() const { return next_; }         // 0x0804c5e4

    // 0x0804d0c4, called by the walkers when they start walking: an NPC that
    // stays off screen for limit_ walks goes inactive (Entity::kFlagActive).
    void NoteWalk();
    void MakeHurtable();                                     // 0x0804d048

 private:
    friend class NPCBrain;
    friend class NPCWalkerBrain;
    friend class NPCGroundWalkerBrain;
    friend class NPCStanderBrain;
    using SM = StateMachine<SideScrollingNPC>;

    bool AnimationDone() { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }
    void SetBrain(u32 kind);                                 // 0x0804c5f0
    void SleepOffScreen(u32 limit) {                         // 0x0804d09c
        offScreenWalks_ = 0;
        sleepOffScreen_ = true;
        limit_ = limit;
        flags_ |= kFlagActive;
    }
    void AddToList();                                        // 0x0804cd30
    void RemoveFromList();                                   // 0x0804cda0

    static const SM::State kIdleState, kMoveState, kTurnState;
    static SideScrollingNPC* sFirst;   // 0x030020e4
    static SideScrollingNPC* sLast;    // 0x030020e8
    static SideScrollingNPC* sCursor;  // 0x030000a4
    static s32 sCount;                 // 0x030020e0
    static s32 sCursorIndex;           // 0x030020ec

    SM sm_;                            // +0xd8
    NPCSensor* sensor_ = nullptr;      // +0x10c
    NPCBrain* brain_ = nullptr;        // +0x110
    u8 flags114_ = 0;                  // +0x114 bit 0 saved and restored, never read
    ClockTime unused118_;              // +0x118
    ClockTime lifetime_;               // +0x120 despawning walkers: 3 seconds
    bool frozen_ = false;              // +0x128
    s32 unused12c_ = 0xa00;            // +0x12c
    Fixed speed_;                      // +0x134
    Position home_;                    // +0x138
    u8 unused140_ = 0;                 // +0x140
    const NPCDef* def_;                // +0x144
    // Its Attacker part (vtable 0x02005304): touching it deals a point (0x0804d094).
    FixedAttacker touchAttacker_{0x100};
    u32 unused148_ = 0;                // +0x148
    const u8* savedState_;             // +0x14c
    SideScrollingNPC* next_ = nullptr; // +0x150
    SideScrollingNPC* prev_ = nullptr; // +0x154
    u8 starting_ = 1;                  // +0x158 1 while the constructor runs
    bool despawn_ = false;             // +0x159
    u8 unused15a_ = 0xff;              // +0x15a
    u32 brainKind_ = 0;                // +0x15c
    bool sleepOffScreen_ = false;      // +0x160
    u32 offScreenWalks_ = 0;           // +0x164
    u32 limit_ = 0;                    // +0x168
};

// NPCFriendly (0x0804da40..0x0804e4d0, 0x134 bytes, factory entry
// "NPCFriendly"): a creature (not an NPC) that walks in a direction when told.
// It cannot be hurt.
struct NPCFriendlyDef : PlacedObjectDef {
    u32 direction;   // +0x14 5..7 start facing left
    Fixed speed;     // +0x18 speed and acceleration
};

class NPCFriendly : public SideScrollingCreature {
 public:
    GAME_CLASS(NPCFriendly, SideScrollingCreature)
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x0804da40
    // 0x0804da80. Team 1, 100 hit points.
    NPCFriendly(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type, const PlacedObjectDef* def);
    ~NPCFriendly() override {}                               // 0x0804dbcc
    const char* GetStateName() const override { return sm_.name(); }
    // 0x0804dc10. kMsgDestroyA/B: remove. 0xfd2 / 0xfd6: walk right / left;
    // 0xfd4: walk down; 0xfd8: stop. Any other message below 0xff: play that
    // animation.
    void HandleMessage(Entity* sender, u32 msg) override;
    void Update() override;                                  // 0x0804e2e4
    void TakeDamage(s32) override {}                         // 0x0804e404

    static constexpr u32 kMsgWalkRight = 0xfd2;
    static constexpr u32 kMsgWalkDown = 0xfd4;
    static constexpr u32 kMsgWalkLeft = 0xfd6;
    static constexpr u32 kMsgStop = 0xfd8;

 private:
    using SM = StateMachine<NPCFriendly>;
    void IdleState_Enter() {                                 // 0x0804e40c
        sprite_->SetAnimation(idleAnim_);
        target_ = {0, 0};
    }
    void IdleState_Update() {}                               // 0x0804e434
    void IdleState_Exit() {}                                 // 0x0804e438
    void MoveState_Enter();                                  // 0x0804e43c
    void MoveState_Update() {}                               // 0x0804e4c8
    void MoveState_Exit() {}                                 // 0x0804e4cc
    void Walk(const Position& direction);
    static const SM::State kIdleState, kMoveState;

    SM sm_;                                // +0xd8
    const NPCFriendlyDef* def_;            // +0x10c
    // +0x110 / +0x111: the animations of the two states. Nothing writes them,
    // so they stay as the allocator left them (taken as 0 here).
    u8 idleAnim_ = 0, moveAnim_ = 0;
    Position velocity_{};                  // +0x114
    Position accel_{};                     // +0x11c
    Position target_{};                    // +0x124
    Position direction_{};                 // +0x12c
};

}  // namespace game
