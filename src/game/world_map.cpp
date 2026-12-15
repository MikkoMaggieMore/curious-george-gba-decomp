// UIMapSteppingStone: hand-converted from the machine C++ in
// src/decomp/game/UIMapSteppingStone.cpp (0x08016370..0x080179f8).
#include "game/world_map.hpp"
#include "game/sound.hpp"

namespace game {

const char* const UIMapSteppingStone::kTypeName = "UIMapSteppingStone";

const UIMapSteppingStone::SM::State UIMapSteppingStone::kStartupState = {
    &UIMapSteppingStone::StartupState_Enter, &UIMapSteppingStone::StartupState_Update,
    &UIMapSteppingStone::StartupState_Exit, "StartupState"};
const UIMapSteppingStone::SM::State UIMapSteppingStone::kInactiveState = {
    &UIMapSteppingStone::InactiveState_Enter, &UIMapSteppingStone::InactiveState_Update,
    &UIMapSteppingStone::InactiveState_Exit, "InactiveState"};
const UIMapSteppingStone::SM::State UIMapSteppingStone::kAppearingState = {
    &UIMapSteppingStone::AppearingState_Enter, &UIMapSteppingStone::AppearingState_Update,
    &UIMapSteppingStone::AppearingState_Exit, "AppearingState"};
const UIMapSteppingStone::SM::State UIMapSteppingStone::kActiveState = {
    &UIMapSteppingStone::ActiveState_Enter, &UIMapSteppingStone::ActiveState_Update,
    &UIMapSteppingStone::ActiveState_Exit, "ActiveState"};

Entity* UIMapSteppingStone::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<UIMapSteppingStone, 0x70>())) UIMapSteppingStone(type, def);
}

UIMapSteppingStone::UIMapSteppingStone(u16 type, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20),
      def_(static_cast<const UIMapSteppingStoneDef*>(def)) {
    sprite_ = Sprite::Create(def_->sprite, ToFixed(def_->x), ToFixed(def_->y));
    SpriteOam* oam = sprite_->oam();
    oam->layerIndex = def_->layer;
    oam->layer = def_->layer;
    oam->priority = 3;
    oam->flags &= ~0x20;
    sprite_->SetAnimation(2);
    sm_.Start(this, kStartupState);
}

UIMapSteppingStone::~UIMapSteppingStone() {
    if (sprite_) sprite_->Release();
}

// Sends kMsgShown and a value to onShown, then becomes active. Startup sends 1
// (already there), the appear message 0 (just revealed).
void UIMapSteppingStone::ShowAndActivate(u32 shownValue) {
    SendMessageToTargets(&def_->onShown, this, kMsgShown);
    SendMessageToTargets(&def_->onShown, this, shownValue);
    sm_.Change(this, kActiveState);
}

// 0x080164e8: decides the stone's first state from the save data.
void UIMapSteppingStone::StartupState_Update() {
    if (!def_->isLevel) {
        sm_.Change(this, kInactiveState);
        return;
    }
    SaveData* save = Save();
    if (save->currentLevel() == def_->level) {
        // The walker starts here. Coming back from a level reveals the path on.
        if (save->levelJustFinished()) {
            if (def_->level == 13) {
                // The last level keeps the flag set (faithful to the ROM).
                if (save->LevelState(save->currentLevel()) < 2) save->RaiseLevelState(save->currentLevel(), 2);
            } else {
                save->clear_levelJustFinished();
                SendMessageToTargets(&def_->onNext, this, kMsgMapAppear);
            }
        }
        GetOrCreateMapCursor(this)->AttachCamera();
    }

    if (def_->isGate) {
        if (def_->required == 0 || save->FinishedLevels() < def_->required) {
            SendMessageToTargets(&def_->onShown, this, kMsgHidden);
            sm_.Change(this, kInactiveState);
            return;
        }
        ShowAndActivate(1);
        return;
    }

    u32 state = save->LevelState(def_->level);
    if (state == 0) {
        sm_.Change(this, kInactiveState);
        return;
    }
    if (state > 4) return;  // stays in StartupState (faithful)
    if (state >= 2) {
        SendMessageToTargets(&def_->onNext, this, kMsgMapReveal);
        if (def_->required != 0 && save->FinishedLevels() >= def_->required)
            SendMessageToTargets(&def_->onAltPath, this, kMsgMapReveal);
    }
    ShowAndActivate(1);
}

void UIMapSteppingStone::Update() {
    sm_.Update(this);

    if (!IsOnScreen()) {
        sprite_->SetHidden(true);
        return;
    }
    sprite_->SetHidden(false);

    if (!arrived_ || !gMapCursor || gMapCursor->IsBusy()) return;

    bool back = false, alt = false, forward = false;
    if (AnyKey(gKeypad->local.held, 0x08)) {  // Start
        gGameModes->ForEach([](void* obj) { static_cast<GameMode*>(obj)->OpenPauseMenu(); });
    }

    if (!def_->isLevel) {
        // A path dot: keep the walker going the way it came.
        if (gMapCursor->leftForward() || gMapCursor->leftAlt()) forward = true;
        else if (gMapCursor->leftBack()) back = true;
    } else {
        SaveData* save = Save();
        save->SetCurrentLevel(def_->level);
        const u16 keys = gKeypad->local.held;
        if (AnyKey(keys, 0x01)) SendMessageToTargets(&def_->onEnter, this, kMsgTrigger);  // A
        if (AnyKey(keys, def_->forwardKey)) {
            if (save->LevelState(def_->level) > 1) forward = true;
        } else if (AnyKey(keys, def_->backKey)) {
            back = true;
        } else if (AnyKey(keys, def_->altKey)) {
            if (save->FinishedLevels() >= def_->required) alt = true;
        }
    }

    if (forward) {
        SendMessageToTargets(&def_->onNext, this, kMsgMapForward);
        gMapCursor->set_leftForward(true);
        gMapCursor->set_leftBack(false);
        gMapCursor->set_leftAlt(false);
        arrived_ = false;
    } else if (back) {
        SendMessageToTargets(&def_->onBack, this, kMsgMapBack);
        gMapCursor->set_leftForward(false);
        gMapCursor->set_leftBack(true);
        gMapCursor->set_leftAlt(false);
        arrived_ = false;
    } else if (alt) {
        SendMessageToTargets(&def_->onAltPath, this, kMsgMapForward);
        gMapCursor->set_leftForward(false);
        gMapCursor->set_leftAlt(true);
        gMapCursor->set_leftBack(false);
        arrived_ = false;
    }
}

void UIMapSteppingStone::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgMapAppear) {
        if (!def_->isLevel) {
            sm_.Change(this, kAppearingState);
            return;
        }
        // The walker came back to a level: mark it played and show it.
        SaveData* save = Save();
        if (save->LevelState(save->currentLevel()) < 2) save->RaiseLevelState(save->currentLevel(), 2);
        SendMessageToTargets(&def_->onShown, this, kMsgShown);
        SendMessageToTargets(&def_->onShown, this, 0);
        PlayKeySound(true);
        sm_.Change(this, kActiveState);
    } else if (msg == kMsgMapReveal) {
        if (def_->isLevel) return;
        SendMessageToTargets(&def_->onNext, this, kMsgMapReveal);  // pass it along the path
        sm_.Change(this, kActiveState);
    } else if (msg == kMsgMapForward || msg == kMsgMapBack) {
        gMapCursor->SetTarget(this);  // walk here
    }
}

// 0x080176c0: within 128 x 88 px of the camera (always true with no walker).
bool UIMapSteppingStone::IsOnScreen() const {
    if (!gMapCursor) return true;
    const Fixed cx = gCamera->x, cy = gCamera->y;
    const Fixed x = standX(), y = standY();
    return x >= cx - 0x8000 && x <= cx + 0x8000 && y >= cy - 0x5800 && y <= cy + 0x5800;
}

// 0x080175c4: puts a mark above a level stone: sprite 0x70, animation 1 for a
// played level (state 2), 0 for a finished one (4 and up). States 0, 1 and 3
// get none.
void UIMapSteppingStone::ShowLevelMark() {
    if (def_->level >= 14) return;
    u32 state = Save()->LevelState(def_->level);
    bool finished;
    if (state == 2) finished = false;
    else if (state > 3) finished = true;
    else return;
    EffectDesc d = {};
    d.resource = 0x70;
    d.animation = finished ? 0 : 1;
    d.layer = sprite_->oam()->layer;
    d.layerIndex = sprite_->oam()->layerIndex;
    d.priority = 1;
    d.x = sprite_->x();
    d.y = sprite_->y() - 0x1000;  // 16 px up
    d.drag = 0x100;
    gEffects->Spawn(d);
}

void UIMapSteppingStone::InactiveState_Enter() {
    sprite_->SetAnimation(2);
    sprite_->oam()->control &= ~Sprite::kStopped;
    SendMessageToTargets(&def_->onShown, this, kMsgHidden);
}

void UIMapSteppingStone::AppearingState_Enter() {
    if (gMapCursor) gMapCursor->SetWaiting(true);
    sprite_->SetAnimation(0);
    sprite_->oam()->control &= ~Sprite::kStopped;
    PlayKeySound(false);
}

void UIMapSteppingStone::AppearingState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) sm_.Change(this, kActiveState);
}

void UIMapSteppingStone::AppearingState_Exit() {
    if (gMapCursor) gMapCursor->SetWaiting(false);
    SendMessageToTargets(&def_->onNext, this, kMsgMapAppear);  // the next dot appears
}

void UIMapSteppingStone::ActiveState_Enter() {
    if (!def_->isLevel) {
        sprite_->SetAnimation(1);
    } else {
        sprite_->SetAnimation(3);
        ShowLevelMark();
    }
    sprite_->oam()->control &= ~Sprite::kStopped;
}

void UIMapSteppingStone::ActiveState_Update() {
    if (!def_->isLevel) return;
    u32 state = Save()->LevelState(def_->level);
    if (state != markState_) {
        ShowLevelMark();
        markState_ = state;
    }
}

}  // namespace game
