// The engine's screen base class and the credits. Hand-converted from the ROM;
// see src/game/credits.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "game/sprite.hpp"
#include "game/world.hpp"  // GameMode
#include "gba/hardware.hpp"

namespace game {

// The engine's base for full-screen pages and menus (0x34 bytes, vtable
// 0x02005fdc; 0x0805eb50..0x0805f238). Each frame it runs its current handler,
// counts down timer_ (slot 19 at 0), passes the keypad's pressed / held /
// released keys to slots 21-23 unless input is locked, then calls Tick.
// Pausing it does nothing.
class EngineScreen : public EngineListObject {
 public:
    EngineScreen();                      // 0x0805eb50
    ~EngineScreen() override;            // 0x0805eb98
    void Pause() override {}             // slot 0 0x0805ed20
    void Resume() override {}            // slot 1 0x0805ed24
    // slot 3 0x0805ebcc: run the handler, then (after the start delay) the
    // timer, the key events and Tick().
    void Update() override;
    void OnKilled() override {}          // slot 10 0x0805f220
    virtual void Open();                 // slot 12 0x0805ed60
    virtual void Close();                // slot 13 0x0805ed78
    // slot 14 0x0805edd0: close fading to a colour (the base ignores it).
    virtual void CloseTo(const Rgb15* colour);
    virtual void CloseToWhite();         // slot 15 0x0805ed90
    virtual void OnStart() {}            // slot 16 0x0805f20c: first update
    virtual void OnOpened() {}           // slot 17 0x0805f210
    virtual void Tick() {}               // slot 18 0x0805f214
    virtual void OnTimer() {}            // slot 19 0x0805f218
    virtual void OnClosed() {}           // slot 20 0x0805f21c
    virtual void OnKeyPressed(const u16* keys) { (void)keys; }   // slot 21 0x0805f224
    virtual void OnKeyHeld(const u16* keys) { (void)keys; }      // slot 22 0x0805f228
    virtual void OnKeyReleased(const u16* keys) { (void)keys; }  // slot 23 0x0805f22c

    ObjectList& listeners() { return listeners_; }
    bool closing() const { return closing_ != 0; }  // 0x0805edc8
    void UnlockInput() { inputLocked_ = 0; }        // 0x0805f230
    void LockInput() { inputLocked_ = 1; }          // 0x0805f238
    // 0x0805ed38: OnKilled(), tell the listeners, then Kill().
    void Finish();

 protected:
    void Starting();   // 0x0805efe4: OnStart(), then idle unless it changed the handler
    void Idle() {}     // 0x0805f01c
    void Opening() {}  // 0x0805f020
    void Stopped() {}  // 0x0805f024: no key events
    void SetIdle() { handler_ = &EngineScreen::Idle; }  // 0x0805ed28
    void NotifyListeners();  // 0x0805edec

    ObjectList listeners_;                       // +0x1c
    void (EngineScreen::*handler_)() = &EngineScreen::Starting;  // +0x24
    u32 timer_ = 0;                              // +0x2c frames
    u8 delay_ = 2;                               // +0x30 frames before it starts
    u8 inputLocked_ = 0;                         // +0x31
    u8 closing_ = 0;                             // +0x32
};

// A screen that shows a map (vtable 0x02005f14): input starts locked.
class MapScreen : public EngineScreen {
 public:
    MapScreen();            // 0x0805f028
    ~MapScreen() override;  // 0x0805f054
    void LoadMap(u32 mode, u32 level);  // 0x0805f090: draw it at (0, 0) and wait a frame
    void UnloadMap();                   // 0x0805f0d4
    // Background auto-scrolling (never called).
    void StartAutoScrollX(u8 layer, Fixed speed);  // 0x0805f0f8
    void StopAutoScrollX(u8 layer);                // 0x0805f120
    void StartAutoScrollY(u8 layer, Fixed speed);  // 0x0805f13c
    void StopAutoScrollY(u8 layer);                // 0x0805f164

 protected:
    u32 level_ = u32(-1);  // +0x34
    u8 mapLoaded_ = 0;     // +0x38
};

// A map shown until Start is pressed (vtable 0x02005e4c; never created).
class PictureScreen : public MapScreen {
 public:
    PictureScreen(u32 unused, u32 level);  // 0x0805f180
    ~PictureScreen() override {}           // 0x0806a03c
    void OnStart() override;               // 0x0805f19c: load the map and open
    void OnOpened() override { UnlockInput(); }  // 0x0805f200
    void OnClosed() override;              // 0x0805f1ec: unload and finish
    void OnKeyPressed(const u16* keys) override;  // 0x0805f1c0: Start closes

 private:
    u32 mode_;   // +0x3c never set by the constructor
    u32 pictureLevel_;  // +0x40
};

// What CreditsScreen and CreditsSequence tell their listeners (slot 0, no
// arguments): the screen is closing / a page has finished.
class ScreenListener {
 public:
    virtual void OnScreenDone() = 0;  // slot 0
};

// A background picture (engine class 0x0805be20, vtable 0x02005d74; the
// credits use it on layer 1 with vtable 0x02000ba0).
class BackgroundPicture : public LevelMap {
 public:
    BackgroundPicture(u32 mode, u32 level, s32 x, s32 y);  // 0x0805be20
    ~BackgroundPicture() override;                         // 0x0805be48
    void set_unknown_30(u32 v) { unknown_30_ = v; }       // 0x0805c880
    u32 unknown_30() const { return unknown_30_; }        // 0x0805c884
 private:
    u32 unknown_30_ = 0;  // +0x30
};

// One page of the credits sequence (0x44 bytes, vtable 0x02000ac8): a picture
// shown for a time (0: until skipped), faded in and out; A, B or Start skip it
// when it is skippable. When it closes it tells its listeners and goes.
class CreditsPage : public EngineScreen {
 public:
    CreditsPage(u32 picture, u16 frames, bool skippable);  // 0x080102d4
    ~CreditsPage() override;                               // 0x0801033c
    void Open() override;                                  // 0x08010620
    void Close() override;                                 // 0x08010658
    void Tick() override;                                  // 0x08010388
    void OnClosed() override;                              // 0x080103f4
    void OnKeyPressed(const u16* keys) override;           // 0x080103b0
    ObjectList& pageListeners() { return pageListeners_; }

 private:
    ObjectList pageListeners_;           // +0x34 told slot 0 (finished, !skipped)
    u16 frames_;                         // +0x3c
    u8 skippable_;                       // +0x3e
    u8 skipped_ = 0;                     // +0x3f never set
    BackgroundPicture* picture_;         // +0x40
};

// A listener of credits pages (vptr at +4 after its list node).
class CreditsPageListener {
 public:
    virtual void OnPageDone(bool next) = 0;  // slot 0
    virtual ~CreditsPageListener() {}        // slot 1
    virtual void Slot2() {}                  // slot 2
};

// Runs the pages of kCreditsPages in turn (0x18 bytes at 0x0300206c; vtable
// 0x02000aa8). The table has a single empty entry in this build.
class CreditsSequence : public CreditsPageListener {
 public:
    static void Create();   // 0x0800fe1c
    static void Destroy();  // 0x0800fe38
    CreditsSequence();      // 0x0800fdc0
    ~CreditsSequence() override;  // 0x0800fdf0
    void OnPageDone(bool next) override;  // 0x0800febc
    void Slot2() override {}              // 0x08010898
    void Start() { ShowPage(); }          // 0x0800fe60
    void Stop() {}                        // 0x0800fe6c
    ObjectList& listeners() { return listeners_; }

 private:
    void ShowPage();  // 0x0800fe70

    ObjectList listeners_;            // +0x08 told slot 0 after each page
    u8 page_ = 0;                     // +0x10
    CreditsPage* current_ = nullptr;  // +0x14
};
extern CreditsSequence* gCreditsSequence;  // 0x0300206c

// The credits screen (0x64 bytes, vtable 0x020009e0): shows level 0x37 as a
// background, streams its objects (the scrolling credits) and leaves when
// Start is pressed or StructureEvent command 20 comes.
class CreditsScreen : public EngineListObject, public GameMode {
 public:
    CreditsScreen();                     // 0x0800f4c4
    ~CreditsScreen() override;           // 0x0800f5dc
    void Update() override { sm_.Update(this); }                      // 0x0800f87c
    const char* GetStateName() const override { return sm_.name(); }  // 0x0800fdbc
    void Command20() override { exit_ = 1; }                          // 0x0800fda0
    ObjectList& listeners() { return listeners_; }  // ScreenListener

 private:
    void FadeUpBackgroundState_Enter();        // 0x0800f8e0
    void FadeUpBackgroundState_Update();       // 0x0800f944
    void FadeUpBackgroundState_Exit() {}       // 0x0800fa74
    void DisplayCreditsState_Enter() {}        // 0x0800fa78
    void DisplayCreditsState_Update();         // 0x0800fa7c
    void DisplayCreditsState_Exit() {}         // 0x0800fbac
    void WaitForExitState_Enter() {}           // 0x0800fbb0
    void WaitForExitState_Update();            // 0x0800fbb4
    void WaitForExitState_Exit() {}            // 0x0800fd1c
    void CreditsCompletedState_Enter();        // 0x0800fd20
    void CreditsCompletedState_Update();       // 0x0800fd38
    void CreditsCompletedState_Exit() {}       // 0x0800fd68
    bool Pressed(u16 keys) const;              // 0x0800fd84
    static bool AlwaysFalse() { return false; }  // 0x0800fd9c

    using SM = StateMachine<CreditsScreen>;
    static const SM::State kFadeUpBackgroundState, kDisplayCreditsState, kWaitForExitState,
        kCreditsCompletedState;

    ObjectList listeners_;  // +0x1c told slot 0 when it goes
    // +0x24 GameMode (list node, vptr +0x28)
    SM sm_;                 // +0x2c
    u8 unknown60_ = 1;      // +0x60
    u8 exit_ = 0;           // +0x61
};

// Told the language when the language screen goes (slot 0).
class LanguageListener {
 public:
    virtual void OnLanguageChosen(u32 language) = 0;
};

// The language select screen (0x70 bytes, vtable 0x02000bc8): five flags on
// level 0x3d's background; left and right pick one, A, Start or Select take it.
class LanguageSelectScreen : public EngineListObject {
 public:
    static constexpr s32 kLanguages = 5;
    LanguageSelectScreen();            // 0x08010ac8
    ~LanguageSelectScreen() override;  // 0x08010c58
    void Update() override { sm_.Update(this); }                      // 0x08010e88
    const char* GetStateName() const override { return sm_.name(); }  // 0x080113c8
    ObjectList& listeners() { return listeners_; }

 private:
    void FadeUpBackgroundState_Enter();                   // 0x08010eec
    void FadeUpBackgroundState_Update();                  // 0x08010f2c
    void FadeUpBackgroundState_Exit() {}                  // 0x08011068
    void DisplayLanguageSelectScreenState_Enter() {}      // 0x0801106c
    void DisplayLanguageSelectScreenState_Update();       // 0x08011070
    void DisplayLanguageSelectScreenState_Exit() {}       // 0x08011248
    void LanguageSelectScreenCompletedState_Enter();      // 0x0801124c
    void LanguageSelectScreenCompletedState_Update();     // 0x080112e0
    void LanguageSelectScreenCompletedState_Exit() {}     // 0x08011310
    bool Pressed(u16 keys) const;                         // 0x0801132c
    void ShowSelection();                                 // 0x08011344

    using SM = StateMachine<LanguageSelectScreen>;
    static const SM::State kFadeUpBackgroundState, kDisplayLanguageSelectScreenState,
        kLanguageSelectScreenCompletedState;

    ObjectList listeners_;            // +0x1c
    Sprite* flags_[kLanguages] = {};  // +0x24
    SM sm_;                           // +0x38
    s32 selected_ = 0;                // +0x6c
};

// Told when the title screen goes away: whether Start was pressed (false when
// it timed out, to play the demo).
class TitleScreenListener {
 public:
    virtual void OnTitleDone(bool startPressed) = 0;  // slot 0
};

// The title screen (0xc4 bytes, vtable 0x02000d18; KeyComboListener at +0x1c,
// vtable 0x02000d08). Over map 0x3e it shows four splash pictures one after
// the other (sprite 0x5f), then slides the logo in and waits for Start. Three
// key combinations are registered but the handler ignores them.
class TitleScreen : public EngineListObject, public KeyComboListener {
 public:
    explicit TitleScreen(bool skipIntro);   // 0x08014a1c
    ~TitleScreen() override;                // 0x08014ba8
    void Update() override { sm_.Update(this); }  // 0x0801544c
    const char* GetStateName() const override { return sm_.name(); }  // 0x08015f14
    void OnCombo(KeyComboWatcher*, u32) override {}           // 0x080154b4
    ObjectList& listeners() { return listeners_; }

 private:
    void CreateSprites();     // 0x08014e4c
    void ReleaseSprites();    // 0x08014f5c
    void SkipLogoSlide();     // 0x08015004
    void Animate();           // 0x08015030: one frame of the intro
    bool Pressed(u16 keys) const { return AnyKey(gKeypad->local.pressed, keys); }  // 0x08015ed0
    bool SkipPressed() const {  // 0x08015ee8
        return Pressed(gba::KEY_START) || Pressed(gba::KEY_A);
    }
    static void Show(Sprite* s, bool shown) { s->SetHidden(!shown); }

    void FadeUpBackgroundState_Enter();   // 0x0801581c
    void FadeUpBackgroundState_Update();  // 0x08015898
    void FadeUpBackgroundState_Exit() {}  // 0x080159f0
    void DisplayTitleScreenState_Enter() {}  // 0x080159f4
    void DisplayTitleScreenState_Update();   // 0x080159f8
    void DisplayTitleScreenState_Exit() {}   // 0x08015b50
    void WaitForStartState_Enter() {}     // 0x08015b54
    void WaitForStartState_Update();      // 0x08015b58
    void WaitForStartState_Exit() {}      // 0x08015e68
    void TitleScreenCompletedState_Enter();   // 0x08015e6c
    void TitleScreenCompletedState_Update();  // 0x08015e84
    void TitleScreenCompletedState_Exit() {}  // 0x08015eb4

    using SM = StateMachine<TitleScreen>;
    static const SM::State kFadeUpBackgroundState, kDisplayTitleScreenState,
        kWaitForStartState, kTitleScreenCompletedState;

    // +0x1c KeyComboListener (vptr +0x20)
    ObjectList listeners_;              // +0x24 TitleScreenListener
    KeyComboWatcher* combos_;           // +0x2c
    Sprite* pressStart_ = nullptr;      // +0x30 sprite 0x60
    Sprite* cloudLeft_ = nullptr;       // +0x34 sprite 0x5f, animations 0-2: the title's
    Sprite* cloudRight_ = nullptr;      // +0x38   parts (names inferred)
    Sprite* logo_ = nullptr;            // +0x3c
    Sprite* george_ = nullptr;          // +0x40
    Sprite* splash_ = nullptr;          // +0x44 the splash pictures
    s32 timer_ = 0;                     // +0x48 frames in this phase
    u32 unknown_4c_ = 0;
    u32 phase_ = 0;                     // +0x50
    u32 comboIds_[3] = {};              // +0x54
    SM sm_;                             // +0x60
    u8 unknown_c0_ = 0, unknown_c1_ = 0;
    u8 startPressed_ = 1;               // +0xc2
};

// A menu page: the level data whose group of UI objects makes the page, and
// the map drawn behind it (0x0806b37c).
struct MenuPage {
    u16 level;
    u16 map;
    u16 unknown4;  // 1 for pages 0-5
    u16 pad;
};
extern const MenuPage kMenuPages[36];
// 0x08012fe8 / 0x08013020 and 0x08013004 / 0x08013030: two tables of 24 page
// numbers (0xffff: none) indexed by a menu result (used at 0x0801c000; meaning
// not recovered).
bool HasMenuLinkA(s32 i);
u32  MenuLinkA(s32 i);
bool HasMenuLinkB(s32 i);
u32  MenuLinkB(s32 i);

// The front-end and pause menu (0x90 bytes, vtable 0x02000c90; GameMode at
// +0x24, vtable 0x02000c30). Each page is a group of placed UI objects from a
// level, loaded into a group slot of the level; UI objects drive the menu
// through the GameMode commands. When it closes it tells its handlers
// (SystemEventHandler, list at +0x1c) the result:
//   0 start the level, 1 (Command8), 2 (Command24), 3 back out / Command7,
//   4 Start again, 5 (Command18), 6 (Command22), 7 (Command23).
// With fadeMap the map behind it fades out and in between pages; with
// fadeTiles the pages blend in and out instead.
class MenuScreen : public EngineListObject, public GameMode {
 public:
    MenuScreen(u8 page, u8 slot, bool fadeTiles, bool fadeMap, bool canGoBack,
               bool keepHistory, s32 mapX, s32 mapY);   // 0x080113cc
    ~MenuScreen() override;                             // 0x080114ec
    void Update() override;                             // 0x080118c0
    const char* GetStateName() const override { return sm_.name(); }  // 0x08013398
    ObjectList& handlers() { return handlers_; }

    void Command0(u16 page) override { GoTo(u8(page)); }        // 0x08011980
    void Command18(u32) override { Finish(5, 5); }              // 0x08011990
    void StartLevel() override;                                 // 0x080119ac
    void OpenPauseMenu() override { closing_ = 1; result_ = 4; }  // 0x080119f8
    void Command7() override { Finish(3, 5); }                  // 0x08011a08
    void Command8() override { Finish(1, 7); }                  // 0x08011a24
    void Command24() override;                                  // 0x08011a3c
    void ScrollLayer(u8 layer, Fixed vx, Fixed vy) override;    // 0x08011a64
    void Command20() override;                                  // 0x08011a90
    void Command23() override { closing_ = 1; result_ = 7; }    // 0x08011abc
    void Command22() override { closing_ = 1; result_ = 6; }    // 0x08011acc

 private:
    void Setup(u8 page);           // 0x08011528
    void Close();                  // 0x080115f8
    void Finish(u8 result, u8 sound) { closing_ = 1; result_ = result; PlayMenuSound(sound); }
    void Back();                   // 0x08011adc
    static void SetUpBlend();      // 0x08011b04
    void GoTo(u8 page);            // 0x08011b40
    bool Held(u16 keys) const;     // 0x08012fc4: only while running
    void SaveHistory() const;      // 0x08013040
    u8   RestoreHistory();         // 0x08013058
    u8   CurrentPage() const { u8 p; history_.Top(&p); return p; }
    void BlendStep(u8 level) { SetBlendAlpha(level, u8(15 - level)); }

    void ShutdownState_Enter();                     // 0x08011b88
    void ShutdownState_Update();                    // 0x08011bc0
    void ShutdownState_Exit();                      // 0x08011c04
    void LoadingScreenState_Enter();                // 0x08011c18
    void LoadingScreenState_Update();               // 0x08011cbc
    void LoadingScreenState_Exit();                 // 0x08011f58
    void RunningScreenState_Enter() { running_ = 1; }   // 0x08011f74
    void RunningScreenState_Update();               // 0x08011f7c
    void RunningScreenState_Exit() { running_ = 0; }    // 0x080120c0
    void UnloadingScreenState_Enter();              // 0x080120c8
    void UnloadingScreenState_Update();             // 0x08012100
    void UnloadingScreenState_Exit();               // 0x08012644
    void WaitForEntityDeletionBeforeChangingToLoadingScreenState_Enter() {}  // 0x08013394
    void WaitForEntityDeletionBeforeChangingToLoadingScreenState_Update();   // 0x0801266c
    void WaitForEntityDeletionBeforeChangingToLoadingScreenState_Exit() {}   // 0x08013390
    void FadeUpMapState_Enter();                    // 0x0801279c
    void FadeUpMapState_Update();                   // 0x0801285c
    void FadeUpMapState_Exit();                     // 0x08012ae8
    void ChangeScreenState_Enter();                 // 0x08012afc
    void ChangeScreenState_Update();                // 0x08012b28
    void ChangeScreenState_Exit();                  // 0x08012c58
    void FadeDownMapState_Enter();                  // 0x08012c6c
    void FadeDownMapState_Update();                 // 0x08012c90
    void FadeDownMapState_Exit();                   // 0x08012f10

    using SM = StateMachine<MenuScreen>;
    static const SM::State kShutdownState, kLoadingScreenState, kRunningScreenState,
        kUnloadingScreenState, kWaitForEntityDeletionState, kFadeUpMapState,
        kChangeScreenState, kFadeDownMapState;

    ObjectList handlers_;       // +0x1c
    // +0x24 GameMode (list node, vptr +0x28)
    SM sm_;                     // +0x2c
    u8 ownsLevel_ = 0;          // +0x60 made the level object itself
    u8 ownsPersistent_ = 0;     // +0x61 made the persistent-object registry
    u8 closing_ = 0;            // +0x62
    u8 pageChanged_ = 0;        // +0x63
    u8 running_ = 0;            // +0x64
    u8 backRequested_ = 0;      // +0x65
    u8 canGoBack_;              // +0x66 B goes back a page
    u8 fadeMap_;                // +0x67
    u8 fadeTiles_;              // +0x68
    u8 fadeOnExit_ = 1;         // +0x69
    u8 slot_;                   // +0x6a level group slot the pages use
    u8 blend_ = 0;              // +0x6b
    u8 blendTimer_ = 0;         // +0x6c
    u16 map_ = 0xffff;          // +0x6e map on screen
    u8 result_ = 0;             // +0x70
    s32 mapX_, mapY_;           // +0x74
    ByteStack history_;         // +0x7c pages visited
};
extern u8 gMenuHistorySaved;  // 0x03002070

}  // namespace game
