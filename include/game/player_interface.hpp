// The interfaces between the player and everything else: PlayerObserver
// (things told about player events) and PlayerInterface (the player as other
// objects see it).
#pragma once
#include "game/engine.hpp"
#include "game/world.hpp"

namespace game {

// Something told about player events: the HUD objects implement it. The
// interface (vtable 0x02003124) has 18 handlers, all empty by default; slots
// 0-4 pass a value. What each event means is not recovered: they are named by
// slot, and each implementer's comment says what it does with it.
class PlayerObserver {
 public:
    virtual void OnEvent00(u32 value) { (void)value; }  // 0x080698a0
    virtual void OnEvent01(u32 value) { (void)value; }  // 0x0806989c
    virtual void OnEvent02(u32 value) { (void)value; }  // 0x08069898
    virtual void OnEvent03(u32 value) { (void)value; }  // 0x08069894
    virtual void OnEvent04(u32 value) { (void)value; }  // 0x08069890
    virtual void OnEvent05() {}  // 0x08069adc: the player is out of lives
    virtual void OnEvent06() {}  // 0x0806988c
    virtual void OnEvent07() {}  // 0x08069ad8
    virtual void OnEvent08() {}  // 0x08069888: a cutscene command finished
    virtual void OnEvent09() {}  // 0x08069884
    virtual void OnEvent10() {}  // 0x08069880: creatures take a hit from the player (inferred: a screen-wide attack)
    virtual void OnEvent11() {}  // 0x0806987c
    virtual void OnEvent12() {}  // 0x08069ad4: the player died and has a life left (sent each frame until handled)
    virtual void OnEvent13() {}  // 0x08069878
    virtual void OnEvent14() {}  // 0x08069874
    virtual void OnEvent15() {}  // 0x08069870: the player was killed (among others)
    virtual void OnEvent16() {}  // 0x0806986c
    virtual void OnEvent17() {}  // 0x08069868
    // (slots 5-7, 9, 11 and 12 are not overridden by any converted class)
};

// Second base of SideScrollingPlayer, at +0xd8 (vptr at +0xe4, vtable 0x02000518).
// About 45 virtual handlers, all empty by default. gPlayerInterface points at the
// player through this base while a player exists (set in 0x08008c90).
class PlayerInterface {
 public:
    PlayerInterface();           // 0x08008c90: becomes gPlayerInterface
    virtual ~PlayerInterface();  // 0x08008ccc
    // The defaults (vtable 0x02000518) are empty, or return 0 (0x0800a624..0x0800a6e0).
    virtual void Slot01() {}                         // slot 1 0x0800a6e0
    // slot 2 0x08008d84: tell the observers the player is out of lives (event 5).
    virtual void NotifyOutOfLives();
    virtual void Slot03() {}                         // slot 3 0x0800a6dc
    virtual void AddHealth(s32 amount) { (void)amount; }  // slot 4 0x0800a6bc (24.8; health pickups)
    virtual s32 Health() const = 0;     // slot 5  (player +0x38; meaning inferred)
    virtual s32 MaxHealth() const = 0;  // slot 6  (player +0x3c)
    virtual s32 Value7() const { return 0; }   // slot 7  0x0800a6b8
    virtual s32 Value8() const { return 0; }   // slot 8  0x0800a6b4
    virtual s32 Value9() const { return 0; }   // slot 9  0x0800a6b0 (0 for the player)
    virtual s32 Value10() const { return 0; }  // slot 10 0x0800a6ac (0 for the player)
    virtual void Slot11() {}                   // slot 11 0x0800a6a8
    virtual void Slot12() {}                   // slot 12 0x0800a6a4
    // Cutscene commands (CutSceneEvent). Names come from the player states
    // they enter where there is one; the rest are inferred or numbered.
    virtual void EnterCutsceneMode() {}                     // slot 13 (default 0x0800a6a0) 0x08045b5c
    virtual void ExitCutsceneMode() {}                      // slot 14 (default 0x0800a69c) 0x08045d60 ExitCutsceneModeState
    virtual void StandAt(const Entity::Position& p) { (void)p; }      // slot 15 (default 0x0800a698) 0x080463b4 StandState
    virtual void Command16(u32 mode, u32 arg) { (void)mode; (void)arg; }            // slot 16 (default 0x0800a694) (does nothing for the player)
    virtual void Freeze() {}                                // slot 17 (default 0x0800a690) 0x0804659c FreezeState
    virtual void ReleaseCamera() {}                         // slot 18 (default 0x0800a68c) 0x08046728
    virtual void LockCameraHere() {}                        // slot 19 (default 0x0800a688) 0x08046754
    virtual void LockCameraAt(Fixed x, Fixed y) { (void)x; (void)y; }          // slot 20 (default 0x0800a684) 0x08046798
    virtual void MoveCameraTo(Fixed x, Fixed y) { (void)x; (void)y; }  // slot 21 (default 0x0800a680) 0x080469d0
    virtual void Slot22() {}                                // slot 22 (default 0x0800a67c)
    virtual void SetBodyFlag() {}                           // slot 23 (default 0x0800a678) 0x08046c10 (bit 4 of body +0xe)
    virtual void ClearBodyFlag() {}                         // slot 24 (default 0x0800a674) 0x08046c28
    virtual void Command25() {}                             // slot 25 (default 0x0800a670) (does nothing for the player)
    virtual void StartLevelIntro() {}                       // slot 26 (default 0x0800a66c) 0x08045ef8 LevelStartState
    virtual void StartLevelEnd() {}                         // slot 27 (default 0x0800a668) 0x0804608c LevelEndState
    virtual void StartGameEnd() {}                          // slot 28 (default 0x0800a664) 0x08046220 GameEndState
    virtual void StartRocket() {}                           // slot 29 (default 0x0800a660) 0x08046c44 RocketState
    virtual void StartBubble() {}                           // slot 30 (default 0x0800a65c) 0x08046dcc BubbleState
    virtual void Command31() {}                             // slot 31 (default 0x0800a658) 0x08046f54 (sets HUD mode 4)
    virtual void StartBalloonMinigame() {}                  // slot 32 (default 0x0800a654) 0x08047370 BalloonMinigameState
    virtual s32 Value33() const { return 0; }                       // slot 33 0x0800a650
    virtual Entity::Position GetPosition() const = 0;               // slot 34
    virtual Entity::Position RespawnPosition() const { return {0, 0}; }  // slot 35 0x0800a648 (player 0x08048820)
    virtual void CameraFollowMe() {}                                // slot 36 0x0800a644
    void AddObserver(PlayerObserver* o);     // 0x080513c0 on the list at this+0
    void RemoveObserver(PlayerObserver* o);  // 0x080515f4, or deferred (0x0805145c) while it is being walked
    virtual Entity* Self() = 0;  // slot 37: the player entity behind this interface
    // slot 38 0x0800a640: the camera wrapped round a looping level (the
    // player keeps the empty default).
    virtual void OnCameraWrapped() {}
    virtual void ClampXOn() {}    // slot 39 0x0800a63c
    virtual void ClampXOff() {}   // slot 40 0x0800a638
    virtual void ClampYOn() {}    // slot 41 0x0800a634
    virtual void ClampYOff() {}   // slot 42 0x0800a630
    virtual s32 Value43() const { return 0; }  // slot 43 0x0800a62c
    virtual s32 Value44() const { return 0; }  // slot 44 0x0800a628
    virtual void PlayCutscene(u32 cutscene, Entity* source) { (void)cutscene; (void)source; }  // slot 45 0x0800a624

    // 0x080093e0: whether a pickup of a kind would do anything (health not
    // full; lives below 99); true for the other kinds.
    bool CanCollect(u8 kind) const {
        if (kind == 0) return Health() != MaxHealth();
        if (kind == 3) return (Save()->infiniteLives() ? 99 : Save()->lives()) < 99;
        return true;
    }
    ObjectList& observers() { return observers_; }
    // Bit 0 of the flags: the player ignores the keys (cutscenes).
    bool InputLocked() const { return (iflags_ & 1) != 0; }
    void LockInput(bool v) { iflags_ = u8((iflags_ & ~1) | (v ? 1 : 0)); }
    bool PickupBusy() const { return (iflags_ & 2) != 0; }
    void ClearPickupBusy() { iflags_ &= ~2; }
    // 0x08008d2c: any of the keys held, unless input is locked.
    bool KeyHeld(u16 keys) const { return !InputLocked() && (gKeypad->local.held & keys) != 0; }
    // 0x08008d00: any of the keys pressed this frame, unless input is locked.
    bool KeyPressed(u16 keys) const { return !InputLocked() && (gKeypad->local.pressed & keys) != 0; }
    // Set by pickups every frame they are on their way / animating (bit 1 of
    // the byte at +8; read by the player, meaning not recovered).
    void NotePickupBusy() { iflags_ |= 2; }

 private:
    ObjectList observers_;  // +0x00 the PlayerObservers
    u8 iflags_ = 0;          // +0x08
};
extern PlayerInterface* gPlayerInterface;  // 0x03002028

}  // namespace game
