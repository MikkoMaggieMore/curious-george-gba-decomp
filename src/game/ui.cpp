// UIObject, UIKeypadObserver, UIPasswordWatcher and the password digits,
// hand-converted from the ROM.
#include "game/ui.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "game/sprite.hpp"
#include <cstring>
#include "game/world.hpp"

namespace game {

namespace {
u8 gPasswordDigits[8];        // 0x03000030
u32 gPasswordEntryState;      // 0x0300207c
u8 gPasswordUnknown;          // 0x03000038
}  // namespace

// ---------------------------------------------------------------- UIObject
const char* const UIObject::kTypeName = "UIObject";

UIObject::UIObject(u16 type, Fixed x, Fixed y, u8 priority) : Entity(type, x, y, priority) {
    gPersistentObjects->Register(this);
}

UIObject::~UIObject() {
    gPersistentObjects->Unregister(this);
}

// ---------------------------------------------------------------- UIKeypadObserver
const char* const UIKeypadObserver::kTypeName = "UIKeypadObserver";

Entity* UIKeypadObserver::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<UIKeypadObserver, 0x30>())) UIKeypadObserver(type, def);
}

void UIKeypadObserver::Update() {
    const UIKeypadObserverDef* d = def<UIKeypadObserverDef>();
    const KeyChannel* keys = &gKeypad->local;
    if (AnyKey(keys->pressed, d->keys)) SendMessageToTargets(&d->onPressed, this, kMsgTrigger);
    if (AnyKey(keys->held, d->keys)) SendMessageToTargets(&d->onHeld, this, kMsgTrigger);
    if (AnyKey(keys->released, d->keys)) SendMessageToTargets(&d->onReleased, this, kMsgTrigger);
}

// ---------------------------------------------------------------- password
namespace password {

void SetDigit(u32 index, u32 letter) {
    // Drop the vowels A, E, I, O, U (letters 0, 4, 8, 14, 20) from the alphabet.
    u32 digit = letter & 0xff;
    if (digit > 20) --digit;
    if (digit > 14) --digit;
    if (digit > 8) --digit;
    if (digit > 4) --digit;
    if (digit != 0) --digit;
    gPasswordDigits[index & 0xff] = u8(digit > 15 ? 15 : digit);
}

u32 Value() {
    u32 packed = 0;
    for (u32 i = 0; i < 7; ++i) packed |= u32(gPasswordDigits[i] & 0xf) << (4 * i);
    packed |= u32(gPasswordDigits[7]) << 28;
    u32 value;
    std::memcpy(&value, &packed, sizeof value);  // two copies through memcpy in the ROM
    return value;
}

}  // namespace password

// ---------------------------------------------------------------- UIPasswordWatcher
const char* const UIPasswordWatcher::kTypeName = "UIPasswordWatcher";

Entity* UIPasswordWatcher::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<UIPasswordWatcher, 0x30>())) UIPasswordWatcher(type, def);
}

UIPasswordWatcher::UIPasswordWatcher(u16 type, const PlacedObjectDef* def) : PlacedAction(type, def) {
    gPasswordEntryState = 0;
    gPersistentObjects->Register(this);
    gPasswordUnknown = 0;
}

UIPasswordWatcher::~UIPasswordWatcher() {
    gPersistentObjects->Unregister(this);
}

void UIPasswordWatcher::Update() {
    if (def<UIPasswordWatcherDef>()->show) ShowPassword();
}

void UIPasswordWatcher::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStop) gPasswordEntryState = 0;
}

void UIPasswordWatcher::ShowPassword() {
    const u32 value = Save()->MakePassword();
    const UIPasswordWatcherDef* d = def<UIPasswordWatcherDef>();
    for (u32 i = 0; i < 8; ++i) SendMessageToTargets(&d->digits[i], this, (value >> (4 * i)) & 0xf);
}

// ---------------------------------------------------------------- UILayerScroll
const char* const UILayerScroll::kTypeName = "UILayerScroll";

Entity* UILayerScroll::Create(u32, u32, u32, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<UILayerScroll, 0x38>())) UILayerScroll(type, reinterpret_cast<const State*>(savedState), def);
}

UILayerScroll::UILayerScroll(u16 type, const State* saved, const PlacedObjectDef* def)
    : Entity(type, 0, 0, 0x20), def_(static_cast<const UILayerScrollDef*>(def)), state_(*saved) {
    if (state_.remaining > 0) flags_ |= kFlagActive;
}

void UILayerScroll::ScrollX(u8 layer, Fixed speed, bool off) {
    BackgroundLayer* bg = gDisplay->map.layers[layer];
    if (!bg) return;
    if (off) {
        bg->DisableAutoScrollX();
    } else {
        bg->EnableAutoScrollX();
        bg->SetAutoScrollSpeedX(speed);
    }
}

void UILayerScroll::ScrollY(u8 layer, Fixed speed, bool off) {
    BackgroundLayer* bg = gDisplay->map.layers[layer];
    if (!bg) return;
    if (off) {
        bg->DisableAutoScrollY();
    } else {
        bg->EnableAutoScrollY();
        bg->SetAutoScrollSpeedY(speed);
    }
}

void UILayerScroll::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStop) {
        if (def_->initialSpeedX != 0) ScrollX(def_->layer, 0, false);
        if (def_->initialSpeedY != 0) ScrollY(def_->layer, 0, false);
        state_.running = 0;
    } else {
        state_.running = 1;
    }
}

void UILayerScroll::Update() {
    const Camera* camera = gCamera;
    if (!state_.running) return;
    const u8 layer = def_->layer;

    if (state_.remaining > 0 || def_->duration == 0) {
        Fixed sx, sy;
        if (def_->duration != 0) {
            state_.remaining -= 4;
            const s32 t = (state_.remaining << 4) / (def_->duration >> 4);  // 24.8, 1 -> 0
            sx = def_->finalSpeedX + Fixed((s64(def_->initialSpeedX - def_->finalSpeedX) * t) >> 8);
            sy = def_->finalSpeedY + Fixed((s64(def_->initialSpeedY - def_->finalSpeedY) * t) >> 8);
        } else {
            sx = def_->finalSpeedX;
            sy = def_->finalSpeedY;
        }

        if (state_.remaining < 1 && def_->duration != 0) {
            // Finished.
            if (def_->finalSpeedX != 0 || def_->initialSpeedX != 0) ScrollX(layer, def_->finalSpeedX, false);
            if (def_->finalSpeedY != 0 || def_->initialSpeedY != 0) ScrollY(layer, def_->finalSpeedY, false);
            if (def_->stopAtEnd) {
                ScrollX(layer, def_->finalSpeedX, true);
                ScrollY(layer, def_->finalSpeedY, true);
                state_.running = 0;
            }
            SendMessageToTargets(&def_->onDone, this, kMsgTrigger);
            return;
        }
        if (camera) {
            if (def_->followCameraX) sx += camera->dx;
            if (def_->followCameraY) sy += camera->dy;
        }
        if (sx != 0) ScrollX(layer, sx, false);
        if (sy != 0) ScrollY(layer, sy, false);
    } else if (!def_->stopAtEnd && camera) {
        // Finished and holding: keep following the camera.
        if (def_->followCameraX) ScrollX(layer, camera->dx, false);
        if (def_->followCameraY) ScrollY(layer, camera->dy, false);
    }
}

// ---------------------------------------------------------------- PlacedMessageBox
const char* const PlacedMessageBox::kTypeName = "PlacedMessageBox";
s32 PlacedMessageBox::sendDelay_ = 0;

const PlacedMessageBox::SM::State PlacedMessageBox::kIdleState = {
    &PlacedMessageBox::IdleState_Enter, &PlacedMessageBox::IdleState_Update,
    &PlacedMessageBox::IdleState_Exit, "IdleState"};
const PlacedMessageBox::SM::State PlacedMessageBox::kActiveState = {
    &PlacedMessageBox::ActiveState_Enter, &PlacedMessageBox::ActiveState_Update,
    &PlacedMessageBox::ActiveState_Exit, "ActiveState"};
const PlacedMessageBox::SM::State PlacedMessageBox::kSendChoiceState = {
    &PlacedMessageBox::SendChoiceState_Enter, &PlacedMessageBox::SendChoiceState_Update,
    &PlacedMessageBox::SendChoiceState_Exit, "SendChoiceState"};

// Factory entry "UI_MessageBox" (table 0x0806a858).
Entity* PlacedMessageBox::Create(u32 x, u32 y, u32, u32 d, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedMessageBox, 0x80>())) PlacedMessageBox(Fixed(x), Fixed(y), d, type, def);
}

PlacedMessageBox::PlacedMessageBox(Fixed x, Fixed y, u32, u16 type, const PlacedObjectDef* def)
    : Entity(type, x, y, 0x20), def_(static_cast<const PlacedMessageBoxDef*>(def)), choice_(def_->initialChoice) {
    box_ = Sprite::Create(def_->sprite, ToFixed(def_->x), ToFixed(def_->y), def_->layer, 0, 1, 0);

    const SpriteFrame& frame = box_->CurrentFrame();
    const SpritePoint* p = frame.points();
    for (u8 n = frame.pointCount; n != 0; --n, ++p) {
        if (p->type == 1) {
            choice1X_ = ToFixed(p->x);
            choice1Y_ = ToFixed(p->y);
        }
        if (p->type == 2) {
            choice0X_ = ToFixed(p->x);
            choice0Y_ = ToFixed(p->y);
        }
    }

    // (The ROM adds the level x to both offsets here; SelectChoice* fix it up.)
    constexpr u16 kCursorSprite = 0x67;
    cursor_ = Sprite::Create(kCursorSprite, ToFixed(def_->x + FromFixed(choice1X_)),
                             ToFixed(def_->x + FromFixed(choice1Y_)), def_->layer, 0, 0, 0);
    box_->HideCounted();
    cursor_->HideCounted();
    Pause();
    sm_.Start(this, kIdleState);
}

PlacedMessageBox::~PlacedMessageBox() {
    if (box_) box_->Release();
    if (cursor_) cursor_->Release();
}

void PlacedMessageBox::HandleMessage(Entity*, u32) {
    if (sm_.Is(kIdleState)) sm_.Change(this, kActiveState);
}

void PlacedMessageBox::SelectChoice0() {
    cursor_->SetScreenX(FromFixed(choice0X_) + def_->x);
    cursor_->SetScreenY(FromFixed(choice0Y_) + def_->y);
    cursor_->SetAnimation(0);
    choice_ = 0;
}

void PlacedMessageBox::SelectChoice1() {
    cursor_->SetScreenX(FromFixed(choice1X_) + def_->x);
    cursor_->SetScreenY(FromFixed(choice1Y_) + def_->y);
    if (cursor_->AnimationCount() != 0) cursor_->SetAnimation(1);
    choice_ = 1;
}

// Hidden and paused (sets the pause count directly, like PlacedTimer).
void PlacedMessageBox::IdleState_Enter() {
    box_->SetHidden(true);
    cursor_->SetHidden(true);
    OnPause();
    pauseCount_ = 1;
}

void PlacedMessageBox::IdleState_Exit() {
    box_->SetHidden(false);
    cursor_->SetHidden(false);
    OnResume();
    pauseCount_ = 0;
}

void PlacedMessageBox::ActiveState_Enter() {
    PauseAllObjects();
    Resume();
    if (choice_ == 0) SelectChoice0();
    else SelectChoice1();
}

void PlacedMessageBox::ActiveState_Update() {
    constexpr u16 kKeyA = 1u << 0, kKeyRight = 1u << 4, kKeyLeft = 1u << 5;
    const u16 pressed = gKeypad->local.pressed;
    if (pressed & (kKeyRight | kKeyLeft)) {
        if (choice_ == 0) SelectChoice1();
        else SelectChoice0();
        PlayMenuSound(0);
    }
    if (AnyKey(pressed, kKeyA)) sm_.Change(this, kSendChoiceState);
}

void PlacedMessageBox::ActiveState_Exit() {
    Pause();
    ResumeAllObjects();
}

void PlacedMessageBox::SendChoiceState_Enter() {
    sendDelay_ = 5;
}

void PlacedMessageBox::SendChoiceState_Update() {
    if (--sendDelay_ >= 1) return;
    if (choice_ == 0) {
        SendMessageToTargets(&def_->onChoice0, this, kMsgTrigger);
        PlayMenuSound(3);
    } else {
        SendMessageToTargets(&def_->onChoice1, this, kMsgTrigger);
        PlayMenuSound(2);
    }
    Kill();
}

// ---------------------------------------------------------------- UIButton
const char* const UIButton::kTypeName = "UIButton";

const UIButton::SM::State UIButton::kCantCallVirtualFnInCtorState = {
    &UIButton::CantCallVirtualFnInCtorState_Enter, &UIButton::CantCallVirtualFnInCtorState_Update,
    &UIButton::CantCallVirtualFnInCtorState_Exit, "CantCallVirtualFnInCtorState"};
const UIButton::SM::State UIButton::kLostFocusState = {
    &UIButton::LostFocusState_Enter, &UIButton::LostFocusState_Update, &UIButton::LostFocusState_Exit,
    "LostFocusState"};
const UIButton::SM::State UIButton::kHasFocusState = {
    &UIButton::HasFocusState_Enter, &UIButton::HasFocusState_Update, &UIButton::HasFocusState_Exit,
    "HasFocusState"};
const UIButton::SM::State UIButton::kGainingFocusState = {
    &UIButton::GainingFocusState_Enter, &UIButton::GainingFocusState_Update,
    &UIButton::GainingFocusState_Exit, "GainingFocusState"};
const UIButton::SM::State UIButton::kLosingFocusState = {
    &UIButton::LosingFocusState_Enter, &UIButton::LosingFocusState_Update,
    &UIButton::LosingFocusState_Exit, "LosingFocusState"};
const UIButton::SM::State UIButton::kActivatedState = {
    &UIButton::ActivatedState_Enter, &UIButton::ActivatedState_Update, &UIButton::ActivatedState_Exit,
    "ActivatedState"};

// Factory entry "UI_Button" (table 0x0806a868).
Entity* UIButton::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<UIButton, 0x6c>())) UIButton(type, def);
}

UIButton::UIButton(u16 type, const PlacedObjectDef* def)
    : UIObject(type, ToFixed(def->x), ToFixed(def->y), 0x20), def_(static_cast<const UIButtonDef*>(def)) {
    sprite_ = Sprite::Create(def_->sprite, ToFixed(def_->x), ToFixed(def_->y));
    SpriteOam* oam = sprite_->oam();
    oam->layerIndex = def_->layer;
    oam->layer = def_->layer;
    oam->priority = def_->priority;
    oam->control &= ~Sprite::kStopped;
    // Set without running its enter handler: virtual calls are not safe here.
    sm_.Set(kCantCallVirtualFnInCtorState);
}

UIButton::~UIButton() {
    if (sprite_) sprite_->Release();
}

void UIButton::Update() {
    if (enabled_) HandleKeys();
    sm_.Update(this);
}

void UIButton::HandleKeys() {
    constexpr u16 kA = 1u << 0, kRight = 1u << 4, kLeft = 1u << 5, kUp = 1u << 6, kDown = 1u << 7;
    const u16 pressed = gKeypad->local.pressed;
    if (AnyKey(pressed, kA)) OnKeyA();
    else if (AnyKey(pressed, kUp)) OnKeyUp();
    else if (AnyKey(pressed, kLeft)) OnKeyLeft();
    else if (AnyKey(pressed, kRight)) OnKeyRight();
    else if (AnyKey(pressed, kDown)) OnKeyDown();
}

// A buttons with nothing to activate ignores A, as does one already activated.
void UIButton::Activate() {
    if (enabled_ && !sm_.Is(kActivatedState) && def_->onActivated.count != 0) activate_ = true;
}

// Move the focus: drop it here and tell the neighbour to take it.
void UIButton::Navigate(const TargetList* list) {
    if (enabled_ && list->count != 0) {
        loseFocus_ = true;
        SendMessageToTargets(list, this, kMsgTrigger);
    }
}

void UIButton::CantCallVirtualFnInCtorState_Update() {
    sm_.Change(this, kLostFocusState);
}

void UIButton::HasFocusState_Enter() {
    ShowFocused();
    gainFocus_ = false;
    enabled_ = true;
}

void UIButton::HasFocusState_Update() {
    if (activate_) sm_.Change(this, kActivatedState);
    if (loseFocus_) sm_.Change(this, kLosingFocusState);
}

void UIButton::LostFocusState_Enter() {
    ShowNormal();
    loseFocus_ = false;
    enabled_ = false;
}

void UIButton::LostFocusState_Update() {
    if (gainFocus_) sm_.Change(this, kGainingFocusState);
}

void UIButton::GainingFocusState_Update() {
    if (AnimationFinished()) sm_.Change(this, kHasFocusState);
}

void UIButton::LosingFocusState_Update() {
    if (AnimationFinished()) sm_.Change(this, kLostFocusState);
}

void UIButton::ActivatedState_Enter() {
    ShowActivated();
    activate_ = false;
    PlayConfirmSound();
}

void UIButton::ActivatedState_Update() {
    if (AnimationFinished()) sm_.Change(this, kHasFocusState);
}

// ---------------------------------------------------------------- UIPasswordCharacter
const char* const UIPasswordCharacter::kTypeName = "UIPasswordCharacter";

const UIPasswordCharacter::SM::State UIPasswordCharacter::kInactiveState = {
    &UIPasswordCharacter::InactiveState_Enter, &UIPasswordCharacter::InactiveState_Update,
    &UIPasswordCharacter::InactiveState_Exit, "InactiveState"};
const UIPasswordCharacter::SM::State UIPasswordCharacter::kActiveState = {
    &UIPasswordCharacter::ActiveState_Enter, &UIPasswordCharacter::ActiveState_Update,
    &UIPasswordCharacter::ActiveState_Exit, "ActiveState"};
const UIPasswordCharacter::SM::State UIPasswordCharacter::kCancelState = {
    &UIPasswordCharacter::CancelState_Enter, &UIPasswordCharacter::CancelState_Update,
    &UIPasswordCharacter::CancelState_Exit, "CancelState"};
const UIPasswordCharacter::SM::State UIPasswordCharacter::kCompleteState = {
    &UIPasswordCharacter::CompleteState_Enter, &UIPasswordCharacter::CompleteState_Update,
    &UIPasswordCharacter::CompleteState_Exit, "CompleteState"};

// Factory entry "UI_PasswordCharacter" (table 0x0806a8c8).
Entity* UIPasswordCharacter::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<UIPasswordCharacter, 0x6c>())) UIPasswordCharacter(type, def);
}

UIPasswordCharacter::UIPasswordCharacter(u16 type, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20), def_(static_cast<const UIPasswordCharacterDef*>(def)) {
    gPersistentObjects->Register(this);
    const BackgroundLayer* bg = gDisplay->map.layers[def_->layer];
    sprite_ = Sprite::Create(def_->sprite, ToFixed(def_->x), ToFixed(def_->y), def_->layer,
                             Display::Priority(bg), def_->spriteArg, 0);
    sprite_->SetAnimation(1);  // 'B'
    if (def_->hidden) sprite_->SetHidden(true);
    sm_.Start(this, kInactiveState);
}

UIPasswordCharacter::~UIPasswordCharacter() {
    gPersistentObjects->Unregister(this);
    if (sprite_) sprite_->Release();
}

void UIPasswordCharacter::HandleMessage(Entity*, u32 msg) {
    if (msg - kMsgTrigger < 2) {
        sm_.Change(this, kActiveState);
    } else if (msg == kMsgStop) {
        sm_.Change(this, kInactiveState);
    } else if (msg < 26) {
        // Digit value -> letter, stepping over the vowels.
        u32 n = u8(msg + 1);
        if (n != 0) n = u8(n + 1);
        if (n > 4) n = u8(n + 1);
        if (n > 8) n = u8(n + 1);
        if (n > 14) n = u8(n + 1);
        if (n > 20) n = u8(n + 1);
        sprite_->RestartAnimation(u8(n - 1));
        sm_.Change(this, kCompleteState);
    }
}

void UIPasswordCharacter::InactiveState_Enter() {
    if (!sprite_) return;
    sprite_->RestartAnimation(1);
    sprite_->SetHidden(true);
}

void UIPasswordCharacter::ActiveState_Enter() {
    if (!sprite_) return;
    sprite_->SetHidden(false);
    while (sprite_->holdCount() != 0) sprite_->Unhold();
}

void UIPasswordCharacter::ActiveState_Update() {
    constexpr u16 kA = 1u << 0, kB = 1u << 1, kUp = 1u << 6, kDown = 1u << 7;
    const u16 pressed = gKeypad->local.pressed;
    if (AnyKey(pressed, kA)) Confirm();
    else if (AnyKey(pressed, kB)) Cancel();
    else if (AnyKey(pressed, kUp)) NextLetter();
    else if (AnyKey(pressed, kDown)) PrevLetter();
    sprite_->Step();

    if (confirmed_) {
        SendMessageToTargets(&def_->onConfirm, this, kMsgStart);
        sm_.Change(this, kCompleteState);
    } else if (cancelled_) {
        SendMessageToTargets(&def_->onCancel, this, kMsgStart);
        sm_.Change(this, kCancelState);
    }
}

void UIPasswordCharacter::CancelState_Update() {
    sm_.Change(this, kInactiveState);
}

void UIPasswordCharacter::CompleteState_Enter() {
    sprite_->SetHidden(false);
    confirmed_ = false;
    sprite_->SetFrame(0);
    sprite_->Hold();
}

// Ignored on the first frame of the state (the key that activated it).
void UIPasswordCharacter::Confirm() {
    if (confirmed_ || sm_.frames() == 1) return;
    confirmed_ = true;
    password::SetDigit(def_->position, sprite_->Animation());
    if (def_->position == 7) {
        SaveData* save = Save();
        if (!save->LoadPassword(password::Value())) {
            save->set_lives(5);
            save->SetProgress(0);
            SendMessageToTargets(&def_->onInvalid, this, kMsgTrigger);
        } else {
            SendMessageToTargets(&def_->onValid, this, kMsgTrigger);
        }
    }
    PlayKeySound(false);
}

void UIPasswordCharacter::Cancel() {
    if (cancelled_ || sm_.frames() == 1) return;
    cancelled_ = true;
    PlayKeySound(true);
}

void UIPasswordCharacter::NextLetter() {
    if (!sprite_) return;
    const s32 current = sprite_->Animation();
    s32 next = current + 1;
    if (IsVowel(next)) next = current + 2;
    if (next > 19) next = 1;  // past 'T': back to 'B'
    sprite_->RestartAnimation(u8(next));
}

void UIPasswordCharacter::PrevLetter() {
    if (!sprite_) return;
    const s32 current = sprite_->Animation();
    s32 prev = current - 1;
    if (IsVowel(prev)) prev = current - 2;
    if (prev < 0) prev = 19;
    sprite_->RestartAnimation(u8(prev));
}

}  // namespace game
