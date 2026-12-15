// The language select screen (0x08010ac8..0x080113cc). Hand-converted from
// the ROM.
#include "game/screen.hpp"
#include "game/display.hpp"
#include "game/sprite.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {
constexpr u16 kFlagSprite = 0x19;
constexpr u32 kBackgroundLevel = 0x3d;
}  // namespace

const LanguageSelectScreen::SM::State LanguageSelectScreen::kFadeUpBackgroundState = {
    &LanguageSelectScreen::FadeUpBackgroundState_Enter,
    &LanguageSelectScreen::FadeUpBackgroundState_Update,
    &LanguageSelectScreen::FadeUpBackgroundState_Exit, "FadeUpBackgroundState"};
const LanguageSelectScreen::SM::State LanguageSelectScreen::kDisplayLanguageSelectScreenState = {
    &LanguageSelectScreen::DisplayLanguageSelectScreenState_Enter,
    &LanguageSelectScreen::DisplayLanguageSelectScreenState_Update,
    &LanguageSelectScreen::DisplayLanguageSelectScreenState_Exit,
    "DisplayLanguageSelectScreenState"};
const LanguageSelectScreen::SM::State LanguageSelectScreen::kLanguageSelectScreenCompletedState = {
    &LanguageSelectScreen::LanguageSelectScreenCompletedState_Enter,
    &LanguageSelectScreen::LanguageSelectScreenCompletedState_Update,
    &LanguageSelectScreen::LanguageSelectScreenCompletedState_Exit,
    "LanguageSelectScreenCompletedState"};

// Flags at x = 32, 77, 122, 167 and 212, y = 76.
LanguageSelectScreen::LanguageSelectScreen() : EngineListObject(0x80) {
    flags_[0] = Sprite::Create(kFlagSprite, 0x2000, 0x4c00, false);
    for (s32 i = 1; i < kLanguages; ++i)
        flags_[i] = Sprite::Create(kFlagSprite, 0x4d00 + (i - 1) * 0x2d00, 0x4c00, false);
    ShowSelection();
    WaitForVBlank();
    DrawSprites();
    RunTasks();
    gDisplay->RespawnRefresh();
    sm_.Start(this, kFadeUpBackgroundState);
}

LanguageSelectScreen::~LanguageSelectScreen() {
    const u32 language = u32(selected_);
    listeners_.ForEach([language](void* l) {
        static_cast<LanguageListener*>(l)->OnLanguageChosen(language);
    });
}

void LanguageSelectScreen::FadeUpBackgroundState_Enter() {
    gDisplay->LoadMap(1, kBackgroundLevel, 0, 0, true);
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
}

void LanguageSelectScreen::FadeUpBackgroundState_Update() {
    sm_.Change(this, kDisplayLanguageSelectScreenState);
}

bool LanguageSelectScreen::Pressed(u16 keys) const { return AnyKey(gKeypad->local.pressed, keys); }

// Each flag has an off and a lit animation (2n, 2n + 1).
void LanguageSelectScreen::ShowSelection() {
    for (s32 i = 0; i < kLanguages; ++i) flags_[i]->SetAnimation(u8(i * 2 + (selected_ == i)));
}

void LanguageSelectScreen::DisplayLanguageSelectScreenState_Update() {
    if (Pressed(gba::KEY_LEFT) && --selected_ < 0) selected_ += kLanguages;
    if (Pressed(gba::KEY_RIGHT) && ++selected_ >= kLanguages) selected_ -= kLanguages;
    ShowSelection();
    if (Pressed(gba::KEY_A) || Pressed(gba::KEY_START) || Pressed(gba::KEY_SELECT)) {
        Save()->set_language(u32(selected_));
        SelectTextBank(u32(selected_) + 7);
        sm_.Change(this, kLanguageSelectScreenCompletedState);
    }
}

void LanguageSelectScreen::LanguageSelectScreenCompletedState_Enter() {
    for (Sprite*& flag : flags_) {
        if (flag) flag->Release();
        flag = nullptr;
    }
    gScreenFader->FadeToColour(30, 0);
}

void LanguageSelectScreen::LanguageSelectScreenCompletedState_Update() {
    if (gScreenFader->ColourFadeDone()) {
        gDisplay->UnloadMap();
        Kill();
    }
}

}  // namespace game
