// Front-end objects: UIObject (base of the menu widgets), the keypad observer
// and the password watcher. Hand-converted from the ROM; see src/game/ui.cpp.
#pragma once
#include "game/actions.hpp"
#include "game/sprite.hpp"
#include "game/sound.hpp"

namespace game {

// UIObject (0x0801b494..): an Entity that registers with the persistent-object
// registry for its lifetime. Base of UIButton.
class UIObject : public Entity {
 public:
    static const char* const kTypeName;
    static TypeId GetTypeId() { return &kTypeName; }                     // 0x0801b550
    void* Cast(TypeId id) override { return id == GetTypeId() ? this : Entity::Cast(id); }  // 0x0801b494
    const char* GetClassName() const override { return "UIObject"; }     // 0x0801b540

    UIObject(u16 type, Fixed x, Fixed y, u8 priority);  // 0x0801b4b4
    ~UIObject() override;                                // 0x0801b504
    virtual void vf1A() {}                               // slot 26 0x0801b53c
};

// UIKeypadObserver (0x0801b354..): fires target lists while chosen keys are
// held, pressed or released.
struct UIKeypadObserverDef : PlacedObjectDef {
    u16 keys;              // +0x14 key mask
    u8  pad[2];
    TargetList onHeld;     // +0x18
    TargetList onReleased; // +0x20
    TargetList onPressed;  // +0x28
};
class UIKeypadObserver : public PlacedAction {
 public:
    GAME_PLACED_CLASS(UIKeypadObserver)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801b374
    UIKeypadObserver(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {}  // 0x0801b390
    void Update() override;                                                           // 0x0801b408
};

// The password: eight 4-bit digits kept at 0x03000030, entered as letters.
// The alphabet is the 21 consonants minus 5 more (vowels are skipped), clamped to 16.
namespace password {
void SetDigit(u32 index, u32 letter);  // 0x08018868: letter 0 = 'A'
u32  Value();                          // 0x0801890c: the eight digits as one word
}  // namespace password

// UIPasswordWatcher (0x08018754..): shows the current password, one digit per
// target list (eight lists from +0x18), each frame while enabled.
struct UIPasswordWatcherDef : PlacedObjectDef {
    u8 show;                   // +0x14
    u8 pad[3];
    TargetList digits[8];      // +0x18
};
class UIPasswordWatcher : public PlacedAction {
 public:
    GAME_PLACED_CLASS(UIPasswordWatcher)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08018774
    UIPasswordWatcher(u16 type, const PlacedObjectDef* def);                          // 0x08018790
    ~UIPasswordWatcher() override;                                                    // 0x080187fc
    void Update() override;                                                           // 0x08018834
    void HandleMessage(Entity* sender, u32 msg) override;                             // 0x0801884c
 private:
    void ShowPassword();  // 0x080189f4
};

// UILayerScroll (0x080255e4..0x080259e4, 0x38 bytes): drives a background
// layer's automatic scrolling. Once started, its scroll speed eases from the
// initial to the final value over `duration` (counting down by 4 a frame),
// optionally adding the camera's movement; then it holds the final speed and
// keeps firing onDone. Its progress survives level reloads.
//   kMsgStop        stop (speeds with a non-zero initial value are zeroed)
//   anything else   start
struct UILayerScrollDef : PlacedObjectDef {
    u8    followCameraX;   // +0x14
    u8    followCameraY;   // +0x15
    u8    layer;           // +0x16 background 0-3
    u8    pad17;
    TargetList onDone;     // +0x18 kMsgTrigger every frame once finished
    u8    stopAtEnd;       // +0x20 turn auto-scroll off when finished
    u8    pad21[3];
    s32   duration;        // +0x24 0: hold the initial speed
    Fixed finalSpeedX;     // +0x28
    Fixed initialSpeedX;   // +0x2c
    Fixed finalSpeedY;     // +0x30
    Fixed initialSpeedY;   // +0x34
};

class UILayerScroll : public Entity {
 public:
    // What it saves (8 bytes).
    struct State {  // copied by 0x08069c98 (the out-of-line assignment)
        s32 remaining;
        u8  running : 1;
        u8  bit1 : 1;
        u8  bit2 : 1;
    };

    GAME_PLACED_CLASS(UILayerScroll)
    static Entity* Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def);  // 0x08025638 ("UI_LayerScroll")
    UILayerScroll(u16 type, const State* saved, const PlacedObjectDef* def);                     // 0x08025658
    void Update() override;                                                                      // 0x08025724
    void HandleMessage(Entity* sender, u32 msg) override;                                        // 0x080256c0
    void SaveState(u32* out) const override { *reinterpret_cast<State*>(out) = state_; }         // 0x08025604
    static u32 SavedStateSize() { return sizeof(State); }                                        // 0x08025618
    static void DefaultState(const PlacedObjectDef* def, State* out) {                           // 0x0802561c
        out->remaining = static_cast<const UILayerScrollDef*>(def)->duration;
        out->running = out->bit1 = out->bit2 = 0;
    }

 private:
    // 0x08025958 / 0x08025994: set a layer's auto-scroll speed, or turn it off.
    static void ScrollX(u8 layer, Fixed speed, bool off);
    static void ScrollY(u8 layer, Fixed speed, bool off);

    const UILayerScrollDef* def_;  // +0x2c
    State state_;                  // +0x30
};

// PlacedMessageBox (0x08021420..0x08021bc4, 0x80 bytes; factory "UI_MessageBox"):
// a two-choice box. Hidden and paused until it gets a message; then it pauses
// the rest of the world, lets the player move a cursor between the two choices
// (left/right) and confirm with A, and five frames later sends the chosen
// list and removes itself. The cursor positions are points marked on the box
// sprite's frame (type 2 for choice 0, type 1 for choice 1).
struct PlacedMessageBoxDef : PlacedObjectDef {
    s8 initialChoice;      // +0x14
    u8 pad15[3];
    TargetList onChoice0;  // +0x18
    TargetList onChoice1;  // +0x20
};

class PlacedMessageBox : public Entity {
 public:
    GAME_PLACED_CLASS(PlacedMessageBox)
    static Entity* Create(u32 x, u32 y, u32, u32 d, u16 type, const PlacedObjectDef* def);  // 0x08021440
    PlacedMessageBox(Fixed x, Fixed y, u32 d, u16 type, const PlacedObjectDef* def);        // 0x08021478
    ~PlacedMessageBox() override;                                                          // 0x0802163c
    void Update() override { sm_.Update(this); }                                           // 0x08021694
    const char* GetStateName() const override { return sm_.name(); }                       // 0x08021bac
    void HandleMessage(Entity* sender, u32 msg) override;                                  // 0x080216f8

 private:
    void SelectChoice0();  // 0x08021b04
    void SelectChoice1();  // 0x08021b50

    void IdleState_Enter();          // 0x08021858
    void IdleState_Update() {}       // 0x08021890
    void IdleState_Exit();           // 0x08021894
    void ActiveState_Enter();        // 0x080218cc
    void ActiveState_Update();       // 0x08021908
    void ActiveState_Exit();         // 0x08021a80
    void SendChoiceState_Enter();    // 0x08021aa0
    void SendChoiceState_Update();   // 0x08021aac
    void SendChoiceState_Exit() {}   // 0x08021b00

    using SM = StateMachine<PlacedMessageBox>;
    static const SM::State kIdleState, kActiveState, kSendChoiceState;
    static s32 sendDelay_;  // 0x030020d4 (shared by all boxes)

    SM sm_;                            // +0x2c
    const PlacedMessageBoxDef* def_;   // +0x60
    Sprite* box_ = nullptr;            // +0x64
    Sprite* cursor_ = nullptr;         // +0x68
    s8 choice_;                        // +0x6c
    Fixed choice1X_ = 0, choice1Y_ = 0;  // +0x70 (frame point type 1)
    Fixed choice0X_ = 0, choice0Y_ = 0;  // +0x78 (frame point type 2)
};

// UIButton (0x0801a4d0..0x0801b350, 0x6c bytes; factory "UI_Button"): a menu
// button. It is told to gain focus (any message) or lose it (0xfa4); while
// focused, the d-pad sends a neighbour list kMsgTrigger (which focuses that
// button) and A activates it. Each transition plays a sprite animation:
// 0 activated, 1 normal, 2 focused, 3 gaining focus, 4 losing focus.
// Its state handlers and helpers are virtual (slots 27-55), the state records
// pointing at them by vtable index; the first state exists only to reach
// LostFocusState from the first Update, as the name says.
struct UIButtonDef : PlacedObjectDef {
    TargetList onActivated;  // +0x14
    TargetList down;         // +0x1c
    TargetList onFocused;    // +0x24
    TargetList left;         // +0x2c
    TargetList right;        // +0x34
    TargetList up;           // +0x3c
    u8 unknown44[8];
    u8 priority;             // +0x4c
};

class UIButton : public UIObject {
 public:
    static constexpr u32 kMsgLoseFocus = 0xfa4;

    GAME_CLASS(UIButton, UIObject)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801a4f0
    UIButton(u16 type, const PlacedObjectDef* def);                                  // 0x0801a50c
    ~UIButton() override;                                                            // 0x0801a5e8
    void Update() override;                                                          // 0x0801a628
    const char* GetStateName() const override { return sm_.name(); }                 // 0x0801b338
    void HandleMessage(Entity*, u32 msg) override {                                  // 0x0801a748
        if (msg == kMsgLoseFocus) loseFocus_ = true;   // 0x0801a7c8
        else gainFocus_ = true;                        // 0x0801a7a8
    }
    void vf1A() override {}                                                          // 0x0801b2f4

    virtual void HasFocusState_Enter();         // 27 0x0801a9e8
    virtual void HasFocusState_Update();        // 28 0x0801aa14
    virtual void HasFocusState_Exit() { enabled_ = false; }  // 29 0x0801aca0
    virtual void LostFocusState_Enter();        // 30 0x0801aca8
    virtual void LostFocusState_Update();       // 31 0x0801acd4
    virtual void LostFocusState_Exit() {}       // 32 0x0801ae1c
    virtual void GainingFocusState_Enter() { ShowGainingFocus(); SendFocused(); }  // 33 0x0801ae20
    virtual void GainingFocusState_Update();    // 34 0x0801ae54
    virtual void GainingFocusState_Exit() {}    // 35 0x0801afa0
    virtual void LosingFocusState_Enter() { ShowLosingFocus(); PlayMoveSound(); }  // 36 0x0801afa4
    virtual void LosingFocusState_Update();     // 37 0x0801afd8
    virtual void LosingFocusState_Exit() {}     // 38 0x0801b124
    virtual void ActivatedState_Enter();        // 39 0x0801b128
    virtual void ActivatedState_Update();       // 40 0x0801b164
    virtual void ActivatedState_Exit() { SendActivated(); }  // 41 0x0801b2b0
    virtual void PlayMoveSound() { PlayMenuSound(0); }       // 42 0x0801b2f8
    virtual void PlayConfirmSound() { PlayMenuSound(2); }    // 43 0x0801b304
    virtual void SendFocused() { SendMessageToTargets(&def_->onFocused, this, kMsgTrigger); }      // 44 0x0801b2cc
    virtual void SendActivated() { SendMessageToTargets(&def_->onActivated, this, kMsgTrigger); }  // 45 0x0801b2e0
    virtual void ShowFocused() { sprite_->SetAnimation(2); }        // 46 0x0801a814
    virtual void ShowNormal() { sprite_->SetAnimation(1); }         // 47 0x0801a824
    virtual void ShowGainingFocus() { sprite_->SetAnimation(3); }   // 48 0x0801a834
    virtual void ShowLosingFocus() { sprite_->SetAnimation(4); }    // 49 0x0801a844
    virtual void ShowActivated() { sprite_->SetAnimation(0); }      // 50 0x0801a854
    virtual void OnKeyA() { Activate(); }                           // 51 0x0801a864
    virtual void OnKeyUp() { Navigate(&def_->up); }                 // 52 0x0801a870
    virtual void OnKeyDown() { Navigate(&def_->down); }             // 53 0x0801a880
    virtual void OnKeyLeft() { Navigate(&def_->left); }             // 54 0x0801a890
    virtual void OnKeyRight() { Navigate(&def_->right); }           // 55 0x0801a8a0

 private:
    void HandleKeys();                        // 0x0801a6a0
    void Activate();                          // 0x0801a76c
    void Navigate(const TargetList* list);    // 0x0801a7e8
    bool AnimationFinished() const { return (sprite_->oam()->flags & Sprite::kFinished) != 0; }

    void CantCallVirtualFnInCtorState_Enter() {}  // 0x0801b334
    void CantCallVirtualFnInCtorState_Update();   // 0x0801a8b0
    void CantCallVirtualFnInCtorState_Exit() {}   // 0x0801b330

    using SM = StateMachine<UIButton>;
    static const SM::State kCantCallVirtualFnInCtorState, kLostFocusState, kHasFocusState,
        kGainingFocusState, kLosingFocusState, kActivatedState;

    SM sm_;                         // +0x2c
    const UIButtonDef* def_;        // +0x60
    Sprite* sprite_ = nullptr;      // +0x64
    bool gainFocus_ = false;        // +0x68
    bool loseFocus_ = false;        // +0x69
    bool activate_ = false;         // +0x6a
    bool enabled_ = false;          // +0x6b reads the keypad
};

// UIPasswordCharacter (0x08017a00..0x08018750, 0x6c bytes; factory
// "UI_PasswordCharacter"): one letter of the password entry screen. While
// active, up/down cycle through the consonants B-T, A confirms and B cancels.
// Confirming the last letter checks the password: a valid one loads the save,
// an invalid one starts a new game (5 lives, no levels).
//   kMsgTrigger / kMsgTrigger+1  activate
//   kMsgStop                    deactivate
//   0..25                       show that digit (as its letter) and complete
struct UIPasswordCharacterDef : PlacedObjectDef {
    u8 position;            // +0x14 digit 0-7
    u8 pad15;
    u8 hidden;              // +0x16
    u8 pad17;
    TargetList onConfirm;   // +0x18 kMsgStart
    TargetList onCancel;    // +0x20 kMsgStart
    TargetList onInvalid;   // +0x28 kMsgTrigger (last letter only)
    TargetList onValid;     // +0x30 kMsgTrigger (last letter only)
    u8 spriteArg;           // +0x38
};

class UIPasswordCharacter : public Entity {
 public:
    GAME_PLACED_CLASS(UIPasswordCharacter)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08017a20
    UIPasswordCharacter(u16 type, const PlacedObjectDef* def);                       // 0x08017a3c
    ~UIPasswordCharacter() override;                                                 // 0x08017b68
    void Update() override { sm_.Update(this); }                                     // 0x08017bb8
    const char* GetStateName() const override { return sm_.name(); }                 // 0x08018738
    void HandleMessage(Entity* sender, u32 msg) override;                            // 0x08017c1c

    virtual void Confirm();     // slot 26 0x08018560
    virtual void Cancel();      // slot 27 0x08018664
    virtual void NextLetter();  // slot 28 0x08018684
    virtual void PrevLetter();  // slot 29 0x080186b8

 private:
    static bool IsVowel(s32 letter) {  // 0x080186ec (A E I O U, 0 = A)
        return letter == 0 || letter == 4 || letter == 8 || letter == 14 || letter == 20;
    }

    void InactiveState_Enter();        // 0x08018044
    void InactiveState_Update() {}     // 0x0801806c
    void InactiveState_Exit() {}       // 0x08018070
    void ActiveState_Enter();          // 0x08018074
    void ActiveState_Update();         // 0x080180b8
    void ActiveState_Exit() {}         // 0x080183dc
    void CancelState_Enter() {}        // 0x080183e0
    void CancelState_Update();         // 0x080183e4
    void CancelState_Exit() { cancelled_ = false; }  // 0x08018514
    void CompleteState_Enter();        // 0x0801851c
    void CompleteState_Update() {}     // 0x08018558
    void CompleteState_Exit() {}       // 0x0801855c

    using SM = StateMachine<UIPasswordCharacter>;
    static const SM::State kInactiveState, kActiveState, kCancelState, kCompleteState;

    SM sm_;                                 // +0x2c
    const UIPasswordCharacterDef* def_;     // +0x60
    Sprite* sprite_ = nullptr;              // +0x64
    bool confirmed_ = false;                // +0x68
    bool cancelled_ = false;                // +0x69
};

}  // namespace game
