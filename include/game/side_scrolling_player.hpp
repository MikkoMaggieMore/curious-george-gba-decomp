// SideScrollingPlayer (George; 0x08031a40..0x08048900, 0x1c4 bytes) and the
// parts it owns: the jump component, the camera followers, the scripted
// walk (autopilot) and the emote icon over his head. Hand-converted from the
// ROM; see src/game/side_scrolling_player*.cpp.
#pragma once
#include "game/player_interface.hpp"
#include "game/side_scrolling_creature.hpp"
#include "game/side_scrolling_props.hpp"

namespace game {

class SideScrollingPlayer;

// 0x0804f158: the player's animation number for an action (tables at
// 0x0806e634..); variant is 0 everywhere.
u8 PlayerAnimation(u8 action, u32 variant);

// The player's movement settings: a level-data template record (id 0x76,
// found with FindLevelData). Fields are named as the states use them;
// speeds are 8.8 pixels per frame.
struct PlayerTuning {
    u8    header[0x0c];
    Fixed v0c, v10, v14, v18;
    Fixed airMaxSpeed;      // +0x1c horizontal speed limit in the air
    Fixed ropeClimbSpeed;   // +0x20
    Fixed v24, v28, v2c, v30;
    u8    maxHealth;        // +0x34 whole points
    u8    pad35[3];
    Fixed v38;
    u8    hurtFlashFrames;  // +0x3c flashing after a hit (x8 frames in flash_)
    u8    gravity;          // +0x3d added to the fall speed each frame
    u8    pad3e[2];
    Fixed jumpSpeed;        // +0x40 upward speed of a jump (negated)
    Fixed barsAccel;        // +0x44 along monkey bars
    Fixed barsMaxSpeed;     // +0x48
    Fixed v4c;
    Fixed ropeSwingStep;    // +0x50 rope position step per frame (x256)
    Fixed v54, v58, v5c, v60;
    Fixed swimAccel;        // +0x64
    Fixed swimDrag;         // +0x68 slowing with no input
    Fixed swimUpAccel;      // +0x6c with A held
    Fixed swimUpMax;        // +0x70
    Fixed swimSinkAccel;    // +0x74
    Fixed swimSinkMax;      // +0x78
    Fixed swimMaxSpeed;     // +0x7c
    Fixed v80, v84;
};

// A point that follows a target with limited speed and acceleration, per
// axis (0x28 bytes; 0x080010bc moves it one frame: the velocity steers
// toward a sixteenth of the distance left). The player keeps two: the camera
// focus and the focus's offset from him.
struct Follower {
    void Update();                 // 0x080010bc
    Entity::Position pos;          // +0x00
    Entity::Position target;       // +0x08
    Entity::Position velocity;     // +0x10
    Entity::Position maxSpeed;     // +0x18 velocity limit
    Entity::Position accel;        // +0x20 limit on the velocity change per frame
};

// A scripted walk to an x position (8 bytes, made by the cutscene commands).
struct PlayerAutopilot {
    void Set(SideScrollingPlayer* p, Fixed x) { player = p; targetX = x; }  // 0x080478c8
    bool Arrived() const;          // 0x080478d0: within 3 pixels
    bool RightHeld() const;        // 0x080478f8
    bool LeftHeld() const;         // 0x0804794c
    SideScrollingPlayer* player;   // +0x00
    Fixed targetX;                 // +0x04
};

// The emote icon shown over the player's head in cutscenes (0x40 bytes, vptr
// at +0x3c, vtable 0x0200088c; see src/game/player_icon.cpp). Sprite 0x22,
// 32 pixels above him: it pops up, shows an icon, and pops away again.
class PlayerIcon {
 public:
    PlayerIcon();                  // 0x0800cbe0
    virtual ~PlayerIcon();         // 0x0800cc58
    void Update();                 // 0x0800cc94: follows the player, 32 pixels up
    void Show(u8 icon);            // 0x0800cd2c: 9 makes it disappear
    const char* GetStateName() const { return sm_.name(); }  // 0x0800d320

 private:
    void InactiveState_Enter();        // 0x0800cf74
    void InactiveState_Update() {}     // 0x0800cf98
    void InactiveState_Exit() {}       // 0x0800cf9c
    void AppearingState_Enter();       // 0x0800cfa0
    void AppearingState_Update();      // 0x0800cffc
    void AppearingState_Exit() {}      // 0x0800d130
    void VisibleState_Enter();         // 0x0800d134
    void VisibleState_Update() {}      // 0x0800d1cc
    void VisibleState_Exit() {}        // 0x0800d1d0
    void DissapearingState_Enter();    // 0x0800d1d4 (sic)
    void DissapearingState_Update();   // 0x0800d1e8
    void DissapearingState_Exit() {}   // 0x0800d31c
    void ReleaseSprite();

    using SM = StateMachine<PlayerIcon>;
    static const SM::State kInactiveState;
    static const SM::State kAppearingState;
    static const SM::State kVisibleState;
    static const SM::State kDissapearingState;

    Sprite* sprite_ = nullptr;  // +0x00
    u8 icon_ = 9;               // +0x04 kHidden
    SM sm_;                     // +0x08
};

// The jump component (0x4c bytes, made at 0x08048900; vtable 0x02004aa4):
// OnGround, Jump and Fall states. It also aims the camera a little down while
// he falls.
class PlayerJump {
 public:
    PlayerJump(SideScrollingPlayer* player, Fixed jumpSpeed);  // 0x08048900
    virtual ~PlayerJump() {}
    void Update();                                    // 0x08048998
    void Jump() { sm_.Change(this, kJumpState); }     // 0x08048ef8
    void Fall() { sm_.Change(this, kFallState); }     // 0x08049018
    void Land() { sm_.Change(this, kOnGroundState); } // 0x08049138
    bool Falling() const { return sm_.Is(kFallState); }  // 0x08049258
    u32 airFrames() const { return airFrames_; }

 private:
    using SM = StateMachine<PlayerJump>;
    void OnGroundState_Enter() { grounded_ = true; }  // 0x08048a40
    void OnGroundState_Update() {}                    // 0x08048a48
    void OnGroundState_Exit() {}                      // 0x08048a4c
    void JumpState_Enter();                           // 0x08048a50
    void JumpState_Update();                          // 0x08048ab8
    void JumpState_Exit() {}                          // 0x08048d60
    void FallState_Enter();                           // 0x08048d64
    void FallState_Update();                          // 0x08048d80
    void FallState_Exit() {}                          // 0x08048ec4
    static const SM::State kOnGroundState, kJumpState, kFallState;

    SM sm_;                              // +0x00
    SideScrollingPlayer* player_;        // +0x34
    s32 boostFrames_ = 0;                // +0x38 frames the jump speed is held
    bool grounded_ = false;              // +0x3c
    bool hitCeiling_ = false;            // +0x3d
    bool unused3e_ = false;              // +0x3e
    Fixed jumpSpeed_;                    // +0x40
    u32 airFrames_ = 0;                  // +0x44
};

// The player's states. X(name) for each; the handlers are <name>State_Enter,
// _Update and _Exit.
#define GAME_PLAYER_STATES(X)                                                            \
    X(Stand) X(LevelWaitStart) X(LevelStart) X(LevelEnd) X(GameEnd) X(Idle)             \
    X(DieInitial) X(DieFall) X(Run) X(Dash) X(Turn) X(Crawl) X(CrawlIdle) X(CrawlTurn)  \
    X(StandToCrawl) X(CrawlToStand) X(InAir) X(InAirForward) X(InAirTurn) X(Land)       \
    X(LandRun) X(LevelComplete) X(Teeter) X(Respawn) X(PlayCutsceneSequence)            \
    X(ExitCutsceneMode) X(Freeze) X(EndOfBonusLevel) X(SlideOffLedge)                   \
    X(SlideOffLedgeBackwards) X(GrabLedge) X(ClingToLedge) X(ClimbOntoLedge)            \
    X(ClimbDownLedge) X(SwingOnRope) X(HangOnRope) X(ClimbRope) X(SlideDownRope)        \
    X(TurnOnRope) X(GrabOnMonkeyBars) X(HangOnMonkeyBars) X(TurnOnMonkeyBars)           \
    X(MoveOnMonkeyBars) X(StartSwimming) X(Swim) X(SwimForward) X(SwimTurn)             \
    X(JumpOutOfWater) X(FinishJumpOutOfWater) X(BalloonFloat) X(BalloonFloatTurn)       \
    X(Trampoline) X(Interact) X(Rocket) X(Bubble) X(BalloonMinigame)                    \
    X(RespawnFadeDown) X(RespawnFadeUp)

// Bases (g++ 2.95 layout): SideScrollingCreature at +0, PlayerInterface at
// +0xd8 (vptr +0xe4, vtable 0x02004774). The Attacker part's vtable is
// 0x0200474c: touching him deals one point (0x08043b4c).
class SideScrollingPlayer : public SideScrollingCreature, public PlayerInterface {
 public:
    GAME_CLASS(SideScrollingPlayer, SideScrollingCreature)
    // 0x08031a60. faceRight: start facing right; startInCutscene: start in
    // cutscene mode.
    SideScrollingPlayer(Fixed x, Fixed y, u8 layer, bool startInCutscene, bool faceRight);
    ~SideScrollingPlayer() override;                         // 0x08031e00
    const char* GetStateName() const override { return sm_.name(); }  // 0x080487c0
    void OnResume() override { SideScrollingCreature::OnResume(); }   // 0x08043b7c
    void OnPause() override { SideScrollingCreature::OnPause(); }     // 0x08043b70
    void vf0B(void* out) override;                           // 0x08047a60: the camera's point
    void OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) override;  // 0x08043a9c
    // 0x08043b34: George sets the trigger off (its slot 26, TriggerBox::OnCollision).
    void OnTouchTrigger(HitBox* mine, Entity* trigger, HitBox* theirs) override;
    bool FacingRight() const override { return !facingLeft_; }       // 0x080488a4
    void StepPhysics() override;                             // 0x08031ec0
    void Push(s32 force) override {                          // 0x08044cc4
        pushFrames_ = 6;
        pushForce_ = force;
    }
    void SetFlag1(bool v) override;                          // 0x08047ea0: can be hurt
    Position vf23() const override { return {0x200, -0x100}; }  // 0x08043b54
    void OnDeath() override;                                 // slot 40 0x080427d4
    void OnHurt() override;                                  // slot 41 0x08042578
    void OnFrameEvent(const SpritePoint* ev) override;       // slot 42 0x08047aac

    virtual bool OnGroundNow() const {                       // slot 43 0x08032b54
        return (body_->flags & Body::kOnGround) != 0;
    }
    virtual void vf2C() {}                                   // slot 44 0x08045b54
    // slot 45 0x0804656c: lock input and hand him to an autopilot that walks
    // him to target.x (StandAt also stops him first).
    virtual void SetAutopilot(const Entity::Position& target);
    virtual void vf2E() {}                                   // slot 46 0x08046724
    // slot 47 0x08043b88: 0 normal, 1 the alternative ending, 2 the end of a
    // bonus level.
    virtual void CompleteLevel(u8 kind);
    // slot 48 0x08043f40: show the HUD (Select / L, and each frame while the
    // level waits to start): observer events 13, then 15 and 14 outside
    // the minigames.
    virtual void ShowHud();
    // slot 49 0x08044a74: hurt George. Touches pass hitEffect (a hit
    // effect); DamagePitBox passes 0x1e00 and none.
    virtual void Hurt(s32 damage, bool hitEffect = false);

    // PlayerInterface.
    void AddHealth(s32 amount) override;                     // 0x08047c5c
    s32 Health() const override { return health_.hp; }      // 0x0804881c
    s32 MaxHealth() const override { return health_.max; }   // 0x08048818
    s32 Value9() const override { return 0; }
    s32 Value10() const override { return 0; }
    void EnterCutsceneMode() override;                       // 0x08045b5c
    void ExitCutsceneMode() override;                        // 0x08045d60
    void StandAt(const Entity::Position& p) override;        // 0x080463b4
    void Command16(u32, u32) override {}
    void Freeze() override;                                  // 0x0804659c
    void ReleaseCamera() override;                           // 0x08046728
    void LockCameraHere() override;                          // 0x08046754
    void LockCameraAt(Fixed x, Fixed y) override;            // 0x08046798
    void MoveCameraTo(Fixed x, Fixed y) override;            // 0x080469d0
    void SetBodyFlag() override;                             // 0x08046c10
    void ClearBodyFlag() override;                           // 0x08046c28
    void Command25() override {}                             // 0x08048814
    void StartLevelIntro() override;                         // 0x08045ef8
    void StartLevelEnd() override;                           // 0x0804608c
    void StartGameEnd() override;                            // 0x08046220
    void StartRocket() override;                             // 0x08046c44
    void StartBubble() override;                             // 0x08046dcc
    void Command31() override;                               // 0x08046f54
    void StartBalloonMinigame() override;                    // 0x08047370
    Entity::Position GetPosition() const override { return {sprite_->x(), sprite_->y()}; }  // 0x08048808
    Entity::Position RespawnPosition() const override { return respawn_; }                  // 0x08048820
    Entity* Self() override { return this; }                 // 0x08048804
    void PlayCutscene(u32 icon, Entity*) override { icon_->Show(u8(icon)); }  // 0x08048304
    void CameraFollowMe() override;                          // 0x08047a98 (interface slot 36)
    void ClampXOn() override { flags119_ |= kClampX; }       // 0x08042528 (slots 39-42)
    void ClampXOff() override { flags119_ &= ~kClampX; }     // 0x0804253c
    void ClampYOn() override { flags119_ |= kClampY; }       // 0x08042550
    void ClampYOff() override { flags119_ &= ~kClampY; }     // 0x08042564

    // Used by other objects.
    bool TransformTo(u8 form) { (void)form; return false; }  // 0x08041f20 (a removed feature)
    bool CanBounce() const;                                  // 0x080486d8
    void RequestBounce() { flags119_ |= kBounceRequest; }
    void UpdateRopeGrab(Entity* rope, s32 length, s32 angle);  // 0x0804036c
    void NoteCuriousObject() { flags119_ |= kTouchedCurious; }
    bool HoldingBalloon() const {                            // 0x080482dc
        return balloon_ && !(flags_9b_ & 4);
    }
    bool GrabBalloon(Entity* balloon);                       // 0x08041c5c
    void DropBalloon();                                      // 0x08041e04
    Entity* heldBalloon() const { return balloon_; }
    bool InFallState() const { return jump_->Falling(); }
    s16 fallSpeed() const { return body_->vy; }

    Entity::Position respawn_{};  // +0x180
    s32 field124_ = 0;            // +0x124 bananas still to pay out (kind-2 pickups add 10)

 private:
    friend class PlayerJump;
    using SM = StateMachine<SideScrollingPlayer>;

    // flags118_
    static constexpr u8 kOnRope = 1u << 0, kSwimming = 1u << 1, kBit2 = 1u << 2, kDying = 1u << 3,
                        kLevelDone = 1u << 5, kCameraPointSet = 1u << 6, kBonusEnd = 1u << 7;
    // kLevelDone: CompleteLevel ran (no more rope grabs). kBonusEnd: makes
    // CompleteLevel end a bonus level (never set by the player itself).
    // flags119_ (bit 4 is cleared when he starts a dash; its use is not
    // recovered)
    static constexpr u8 kClampX = 1u << 0, kClampY = 1u << 1, kJumpRequest = 1u << 2,
                        kSavedHurtable = 1u << 3, kBit4 = 1u << 4, kNoWater = 1u << 5,
                        kBounceRequest = 1u << 6, kTouchedCurious = 1u << 7;
    // flags11a_. kRising: camera mode 7 (rising levels) is on and the mode
    // no longer changes. Bit 1 is cleared when he stands on the ground (use
    // not recovered).
    static constexpr u8 kRising = 1u << 0, kBit1 = 1u << 1, kTicking = 1u << 2;

#define GAME_DECLARE_PLAYER_STATE(N) \
    void N##State_Enter();           \
    void N##State_Update();          \
    void N##State_Exit();            \
    static const SM::State k##N##State;
    GAME_PLAYER_STATES(GAME_DECLARE_PLAYER_STATE)
#undef GAME_DECLARE_PLAYER_STATE
    void ChangeState(const SM::State& s) { sm_.Change(this, s); }
    // The observer list walk the ROM inlines at each event.
    template <class Fn> void Notify(Fn fn) {
        observers().ForEach([&fn](void* o) { fn(static_cast<PlayerObserver*>(o)); });
    }
    bool Is(const SM::State& s) const { return sm_.Is(s); }

    // Input (0x0804xxxx): nothing while input is locked (interface flag
    // bit 0, PlayerInterface::InputLocked); the autopilot, when there is
    // one, answers left / right.
    using PlayerInterface::InputLocked;
    bool LeftHeld() const;                     // 0x08040074
    bool RightHeld() const;                    // 0x080400b0
    bool DownHeld() const;                     // 0x080400ec (and copies)
    bool UpHeld() const;                       // 0x08040114 (and copies)
    bool BHeld() const;                        // 0x08040164
    bool ForwardHeld() const;                  // 0x0804018c
    bool BackHeld() const;                     // 0x08040204
    bool APressed() const;                     // 0x0804027c
    bool KeyHeldUnlocked(u16 keys) const;      // 0x08008d2c (interface)

    // Motion.
    void Accelerate(Fixed accel, Fixed decel, Fixed max);  // 0x0803ff54
    void SlowTo(Fixed decel, Fixed max);       // 0x08040018
    void RiseBy(Fixed accel, Fixed max);       // 0x08042320: vy -= accel, down to -max
    void SinkBy(Fixed accel, Fixed max);       // 0x08042344: vy += accel, up to max
    void StopX() { body_->vx = 0; }            // 0x08041e30
    bool InAirNow() const { return !OnGroundNow(); }  // 0x08041e3c
    bool SetBodyBox(u8 kind);                  // 0x0804451c
    static const Box kBodyBoxes[4];
    void SetFlip(bool flipped);
    void SnapToGround();                       // 0x08047f34
    void ClampToLevel();                       // 0x08032aac
    void CheckHazards();                       // 0x08042f90
    // 0x08047a14: the animation for an action (0x0804f158 maps actions to
    // animation numbers); not looping stops it on its last frame.
    void PlayAction(u8 action, bool loop);
    void TurnAround();                         // 0x08047f94
    Fixed FrontX() const;                      // 0x080486a0

    // Tile probes.
    // Tiles 4 and 5 are climbable (ropes and vines), 6 monkey bars.
    static bool IsClimbTile(u8 t) { return t == 4 || t == 5; }
    bool OnClimbTiles() const;                 // 0x08040a54: at his feet and the top of his box
    bool MonkeyBarsOverhead() const;           // 0x08040ab0: at head height, 12 pixels either side
    bool ClimbTileAbove() const;               // 0x08040b88: 8 pixels above his box
    bool HeadroomAbove(s32 height) const;      // 0x08042368
    s32 WaterDepthAt(Fixed x, Fixed y) const;  // 0x08042424
    // 0x0804831c: a platform tile under his front (down to 14 pixels below):
    // Down+A drops through one, and landing on one has its own sound.
    bool OnPlatformTile() const;
    void PushOutOfCeiling();                   // 0x08047fcc
    bool FramePoint(Fixed* x, Fixed* y, u8 type) const;  // 0x08041e5c

    // Camera.
    void SetCameraLeadX(Fixed lead, Fixed speed);     // 0x0804459c
    void SetCameraOffsetY(Fixed offset, Fixed speed); // 0x08044668
    void CreateCamera();                       // 0x0804470c
    void UpdateCamera();                       // 0x080447fc
    void SetCameraMode(u8 mode);               // 0x08048424
    void LookUp() { SetCameraOffsetY(-0x5000, 0x800); }   // 0x080424e4
    void LookDown() { SetCameraOffsetY(0x2800, 0x800); }  // 0x080424f8
    void LookAhead() { SetCameraOffsetY(-0x2800, 0x800); }  // 0x080424d0

    // Invincibility (+0x158): a flashing countdown, a mode bit and a cheat.
    bool Invincible() const;
    u32 flashFrames() const { return flash_ >> 3; }
    void UpdateFlash();

    void Reset();                              // 0x08045858
    void EnterWater(bool diving);              // 0x08041f24
    void LeaveWater();                         // 0x08042270
    void Fall(bool stopRising);                // 0x080416d0
    void Jump();                               // 0x0804152c
    void Land();                               // 0x08041928
    // 0x08041890: let go of a swinging rope, flying off at its speed (at
    // most 5 pixels a frame).
    void LetGoOfRope();
    bool CheckLanding();                       // 0x0804119c
    void UpdateSwimSpeed();                    // 0x080422a8
    void CheckRopeGrab();                      // 0x0804050c
    // 0x080406e0: hang from the swinging rope: slide down to its end, pick
    // the swing frame from its angle, and move with it.
    void FollowRope();
    // 0x08040bbc: the moves every state on a climbing rope shares: let go
    // when off the rope tiles, stand when on the ground, jump off with A.
    void RopeMoves();
    // 0x08040fb8: the moves the monkey-bar states share: drop when no bars
    // overhead, stand when on the ground, jump with A.
    void BarsMoves();
    void GravityOn() { flags_9b_ |= 1; }
    void GravityOff() { flags_9b_ &= ~1; }
    void CheckAutopilot();                     // 0x0804768c
    bool CanBeHurt() const;                    // 0x080479a4
    // 0x080413dc: hold the balloon by his hand point, float, and let go with A.
    void HoldBalloon();
    // The minigame states start alike: no gravity, HUD mode 4 with the
    // level's timer, observers told (event 16).
    void StartMinigame(u8 bodyBox);
    void NotifyOutOfLives() {                  // 0x08044878
        Notify([](PlayerObserver* o) { o->OnEvent05(); });
    }

    // Ground moves (side_scrolling_player_ground.cpp).
    // 0x080433c0: the moves every standing state shares (die, jump, drop
    // through, fall, run, turn, interact); true if one was taken. Otherwise
    // he slows to a stop.
    bool CheckGroundMoves();
    void JumpOrDropThrough();                  // inlined: A on the ground
    static bool IsSolidTile(u8 tile) {         // inlined: the tile kinds he stands on
        return tile == 2 || tile == 10 || tile == 11 || tile == 5 || tile == 1;
    }
    // 0x080432b4: on the ground, solid under the point `near` pixels ahead
    // of him and nothing at `far` pixels ahead (under his feet and a pixel
    // above). Negative distances are behind him.
    bool EdgeAhead(s32 near, s32 far) const;
    bool AtFrontEdge() const { return EdgeAhead(-1, 1); }  // 0x08042e98
    bool AtBackEdge() const { return EdgeAhead(6, 1); }    // 0x08042ea8
    bool NearEdge() const;                     // 0x08042e70: teetering distance
    bool BounceRequested() const {             // 0x08042f5c
        return (flags119_ & kBounceRequest) && body_->vy >= 0;
    }
    bool CrawlSpaceAhead() const;              // 0x08042eb8: a crawl-space tile (8) ahead
    bool OpenAhead() const;                    // 0x08042a7c: nothing 7 pixels ahead at foot level
    bool DropBelowFront() const;               // 0x08042aec: nothing 20 pixels below his front
    bool WaterAhead(s32 dy) const;             // 0x08042b58: water ahead, dy below his feet
    // 0x08042bc4: room to climb up onto a ledge (body moved up and over);
    // keep leaves the body there when it fits.
    bool RoomToClimbUp(bool keep);
    bool CanClimbUp() { return RoomToClimbUp(false); }  // 0x08042c78
    // 0x08042c88: room to hang from the ledge ahead (behind, with back) inside
    // the map; keep leaves the body there when it fits.
    bool RoomToHang(bool keep, bool back);
    bool CanClimbDownLedge();                  // 0x08042d80
    bool HitCeiling() const { return (body_->flags & Body::kBlockedUp) != 0; }
    bool CanGrabLedge() const;                 // 0x080430d4
    void CreateGrip();                         // 0x080431c0
    void DestroyGrip();                        // 0x08043220
    void FollowGrip();                         // 0x08043244
    Fixed LevelWidth() const;                  // inlined: the map's width
    void MoveSpriteToBody() {                  // inlined
        sprite_->SetFixedPosition(body_->x - bodyBox_.x * 0x100, body_->y - bodyBox_.y * 0x100);
    }
    // Bit 7 of the creature flags: the frames set the body box. Off while
    // he hangs from a ledge.
    void FrameBodyBoxOn() { flags_9b_ |= 0x80; }
    void FrameBodyBoxOff() { flags_9b_ &= ~0x80; }
    bool GripOnGround() const { return (grip_->flags & Body::kOnGround) != 0; }

    // Effects (EffectPool entries).
    void SpawnSplash(bool high);               // 0x08048040
    void SpawnDust(Fixed x, Fixed y);          // 0x080480d4 (on platform tiles only)
    void SpawnHitEffect();                     // 0x08048184
    void SpawnBubbles(Fixed x, Fixed y);       // 0x080481ec
    void SpawnWaterRing(Fixed x, Fixed y);     // 0x08048260

    u8 bodyBoxKind_ = 0;              // +0xe8 0 from the frames, 1-4 kBodyBoxes
    u32 upFrames_ = 0, downFrames_ = 0;    // +0xec / +0xf0 Up / Down held while standing
    Fixed ropeDistance_ = 0;          // +0xf4 how far down the rope (x256)
    u32 idleTimer_ = 0;               // +0xf8 frames standing before an idle animation
    Fixed ropeFrameScaleFwd_ = 0;     // +0xfc
    Fixed ropeFrameScaleBack_ = 0;    // +0x100
    bool facingLeft_ = false;         // +0x104
    PlayerAutopilot* autopilot_ = nullptr;  // +0x108
    // +0x10c a 1x1 body at the edge he hangs from, moving with what carries
    // it (0x080431c0).
    Body* grip_ = nullptr;
    Follower* focus_ = nullptr;       // +0x110 the camera's point
    Follower* focusOffset_ = nullptr; // +0x114 the focus's offset from him
    u8 flags118_ = 0;                 // +0x118
    u8 flags119_ = kJumpRequest | kSavedHurtable;  // +0x119
    u8 flags11a_ = 0;                 // +0x11a
    u32 respawnFrames_ = 0;           // +0x11c the respawn blink
    u32 deathFrames_ = 0;             // +0x120 frames since the death fall began
    u32 payoutTimer_ = 0;             // +0x128
    s32 bonusEndDelay_ = 0;           // +0x12c frames before a bonus level ends
    u32 bubbleTimer_ = 0;             // +0x130 frames to the next bubble-game pickup
    u32 bubbleCount_ = 0;             // +0x134 every ninth is the other kind
    u32 pushRightFrames_ = 0;         // +0x138 frames Right has pumped the swing
    u32 pushLeftFrames_ = 0;          // +0x13c
    s32 ropeRegrabFrames_ = 0;        // +0x140 no grabbing a rope (20 after jumping off one)
    s32 barsRegrabFrames_ = 0;        // +0x144 no grabbing bars (15 after dropping off)
    Fixed fallStartY_ = 0;            // +0x148
    Fixed bounceSpeed_ = 0;           // +0x14c on a trampoline
    u32 unknown_150_[2] = {};
    // +0x158 bit 0 invincible mode, bit 1 showing the normal palette, bits 3+
    // frames of flashing left.
    u32 flash_ = 2;
    u16 flashPalette_ = 0x4c;         // +0x15c
    PlayerJump* jump_ = nullptr;      // +0x160
    SideScrollingRope* rope_ = nullptr;      // +0x164
    SideScrollingRope* lastRope_ = nullptr;  // +0x168
    const PlayerTuning* tuning_;      // +0x16c
    // His Attacker part (vtable 0x0200474c): touching him deals a point (0x08043b4c).
    FixedAttacker touchAttacker_{0x100};
    Entity* balloon_ = nullptr;       // +0x170
    PlayerIcon* icon_ = nullptr;      // +0x174
    SoundHandle tickSound_ = nullptr; // +0x178 the last ten seconds of a timed level
    SoundHandle sound17c_ = nullptr;  // +0x17c
    Position cameraPoint_{};          // +0x188
    SM sm_;                           // +0x190
};
extern SideScrollingPlayer* gPlayer;  // 0x030020d8
// A heap cell (0x0804bdb8 makes it) that also holds the current player; the
// rope reaches the player through it.
struct PlayerRef { SideScrollingPlayer* player; };
extern PlayerRef* gPlayerRef;  // 0x030020dc

}  // namespace game
