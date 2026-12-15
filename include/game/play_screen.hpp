// The play screen: the object that runs a level (0x03002014). This is its
// base class (0x080033d4..0x08004884, vtable 0x020003dc); the side-scrolling
// screen (ctor 0x0802dc98, vtable 0x020042ac) derives from it and overrides
// slots 18-23. Names of the hooks are inferred from where they are called.
#pragma once
#include "game/engine.hpp"
#include "game/player_interface.hpp"
#include "game/sprite.hpp"

namespace game {


// The handler the engine calls with system events (secondary base at +0x10,
// vtable 0x020003cc). The numbers are the engine's; what each means is
// inferred from the handler.
class SystemEventHandler {
 public:
    virtual void OnSystemEvent(u32 event) = 0;
};

class PlayScreen : public PlayerObserver, public SystemEventHandler {
 public:
    PlayScreen();                 // 0x080033d4
    virtual ~PlayScreen();        // slot 18 0x08003418
    // slot 19 0x08003454: start running a level: hook the frame handler, watch
    // the player, reset the level's progress and start its clock and music.
    virtual void Start(u32 level);
    virtual void Stop(bool clearScore);  // slot 20 0x08003540
    // slot 21 0x08003528: start again, at a point (the base ignores it).
    virtual void Restart(u32 level, Fixed x, Fixed y) { (void)x; (void)y; Start(level); }
    // slot 22 0x080035e8: ambient sounds, and the end of a demo.
    virtual void Update();
    virtual void OnStart() {}     // slot 23 0x08004fb4
    virtual void OnPause() {}     // slot 24 0x08004fb0
    virtual void OnResume() {}    // slot 25 0x08004fac
    virtual void OnEnterSubScreen() {}  // slot 26 0x08004fa8
    virtual void OnLeaveSubScreen() {}  // slot 27 0x08004fa4
    // slot 28: whether a group of the level's objects should be spawned now
    // (pure here; asked for group 1 on Start and Resume).
    virtual bool ShouldSpawnGroup(u16 slot, u8 level) = 0;

    // Player events.
    void OnEvent05() override;  // 0x0800418c: out of lives
    void OnEvent07() override;  // 0x080043a0
    void OnEvent12() override;  // 0x08004180: died with a life left: restart next frame

    void OnSystemEvent(u32 event) override;  // 0x08003b2c

    void Pause();    // 0x080038e0: freeze the level (the pause menu)
    void Resume();   // 0x080039d0
    // 0x080045c4: play a recorded input (a demo) and show the demo banner.
    void StartDemo(u32 recording);
    // 0x08004618 / 0x080046f0: fade out, pause and park the camera for a
    // screen shown on top of the level; and come back from it.
    void EnterSubScreen();
    void LeaveSubScreen();
    // 0x0800481c (the frame after player event 12): stop, and start again at
    // the player's respawn point.
    void RespawnPlayer();

    void AddListener(PlayScreenListener* l) { ListAdd(&listeners_, l); }
    ObjectList& listeners() { return listeners_; }
    // Placed pickups already collected in this level, by object type id (an
    // extra life is collected once).
    bool Collected(u32 id) const {  // 0x08004888
        for (s32 i = 0; i < collectedCount_; ++i) if (collected_[i] == id) return true;
        return false;
    }
    void AddCollected(u32 id) { collected_[collectedCount_++] = id; }  // 0x0800491c
    void ClearCollected() { collectedCount_ = 0; }

 private:
    void Reload(u32 level, s32 x, s32 y);  // 0x080047dc: redraw the level map at a point
    static void Unload();                  // 0x08004808
    static bool HasLevel() { return true; }  // 0x08004884
    static void OnFrame();                   // 0x08003814: the frame handler (irq 2)

    ObjectList listeners_;        // +0x00 PlayScreenListeners
    // (+0x08 PlayerObserver, +0x10 SystemEventHandler)
    u32 level_ = 0;               // +0x18
    u32 collected_[16];           // +0x1c ids of the pickups taken (CollectedObjects)
    s32 collectedCount_ = 0;      // +0x5c
    Entity::Position savedScroll_;  // +0x60 while paused
    Entity::Position savedCamera_;  // +0x68 while a sub-screen is shown
    u8 demo_ = 0;                 // +0x70 a demo is playing
    u8 over_ = 0;                 // +0x71 game over or quit
    u8 musicWasPlaying_ = 0;      // +0x72
    Sprite* banner_ = nullptr;    // +0x74 the demo banner
    u32 savedSong_ = 0;           // +0x78
};
extern PlayScreen* gPlayScreen;  // 0x03002014
// The side-scrolling screen (0x80 bytes, ctor 0x0802dc98, vtable 0x020042ac):
// sets up the physics world, the collision classes, the level, the camera
// and the player around the base class's Start, and tears them down on Stop.
// Slots 28-30 stay pure here.
class SideScrollingScreen : public PlayScreen {
 public:
    SideScrollingScreen() {}                // 0x0802dc98
    ~SideScrollingScreen() override {}      // slot 18 0x0802dcb8
    void Start(u32 level) override;         // slot 19 0x0802dcd4
    void Stop(bool clearScore) override;    // slot 20 0x0802e588
    void Restart(u32 level, Fixed x, Fixed y) override;  // slot 21 0x0802e0b8
    void Update() override;                 // slot 22 0x0802e65c
    void OnStart() override;                // slot 23 0x0802e538: the blending
    // slot 29: make the player at (x, y) in a layer.
    virtual void CreatePlayer(Fixed x, Fixed y, u8 layer, u8 startValue16, u8 startValue14,
                              u8 startFlag17) = 0;
    virtual void ForgetPlayer() = 0;        // slot 30

 private:
    // The part Start and Restart share, up to the player and the first frame.
    void SetUpLevel();
    u8 unknown_7c_ = 0;  // +0x7c
};

// The level screen the session makes (0x80 bytes, ctor 0x08027b1c, vtable
// 0x0200344c).
class LevelScreen : public SideScrollingScreen {
 public:
    ~LevelScreen() override {}  // slot 18 0x08027b3c
    // slot 28 0x08027bd4: always; loads level 0x36 (the HUD objects) into the
    // slot first.
    bool ShouldSpawnGroup(u16 slot, u8 level) override;
    void CreatePlayer(Fixed x, Fixed y, u8 layer, u8 startValue16, u8 startValue14,
                      u8 startFlag17) override;  // slot 29 0x08027b58
    void ForgetPlayer() override;                // slot 30 0x08027bc4
};
PlayScreen* NewLevelScreen();  // new (0x80) LevelScreen

// MenuScreen, which the play screen opens on Start, is in game/screen.hpp.

extern u8 gInSubScreen;      // 0x03002018
extern u8 gScreenPaused;     // 0x03002019: no ambient sounds
extern u8 gRespawnPending;   // 0x0300201a

}  // namespace game
