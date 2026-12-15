// The title screen (0x08014a1c..0x08015f14). Hand-converted from the ROM.
#include "game/screen.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {
constexpr u32 kTitleMap = 0x3e;
constexpr u16 kTitleSprites = 0x5f;
constexpr u16 kPressStartSprite = 0x60;

// 0x0806b6fc, 0x0806b708, 0x0806b712: {held key, keys in order..., end}.
const u16 kComboUpDownUpRight[] = {0, gba::KEY_UP, gba::KEY_DOWN, gba::KEY_UP, gba::KEY_RIGHT, 0xffff};
const u16 kComboLeftRightLeft[] = {0, gba::KEY_LEFT, gba::KEY_RIGHT, gba::KEY_LEFT, 0xffff};
const u16 kComboUpUpUp[] = {0, gba::KEY_UP, gba::KEY_UP, gba::KEY_UP, 0xffff};

// The splash pictures, in order (animations of sprite 0x5f).
constexpr u8 kSplash[4] = {3, 7, 4, 6};

void ShowFrame() {
    WaitForVBlank();
    DrawSprites();
    RunTasks();
    gDisplay->RespawnRefresh();
}

void ReleaseSprite(Sprite*& s) {
    if (s) s->Release();
    s = nullptr;
}
}  // namespace

const TitleScreen::SM::State TitleScreen::kFadeUpBackgroundState = {
    &TitleScreen::FadeUpBackgroundState_Enter, &TitleScreen::FadeUpBackgroundState_Update,
    &TitleScreen::FadeUpBackgroundState_Exit, "FadeUpBackgroundState"};
const TitleScreen::SM::State TitleScreen::kDisplayTitleScreenState = {
    &TitleScreen::DisplayTitleScreenState_Enter, &TitleScreen::DisplayTitleScreenState_Update,
    &TitleScreen::DisplayTitleScreenState_Exit, "DisplayTitleScreenState"};
const TitleScreen::SM::State TitleScreen::kWaitForStartState = {
    &TitleScreen::WaitForStartState_Enter, &TitleScreen::WaitForStartState_Update,
    &TitleScreen::WaitForStartState_Exit, "WaitForStartState"};
const TitleScreen::SM::State TitleScreen::kTitleScreenCompletedState = {
    &TitleScreen::TitleScreenCompletedState_Enter, &TitleScreen::TitleScreenCompletedState_Update,
    &TitleScreen::TitleScreenCompletedState_Exit, "TitleScreenCompletedState"};

TitleScreen::TitleScreen(bool skipIntro) : EngineListObject(0x80) {
    combos_ = new (PoolAlloc(sizeof(KeyComboWatcher)))
        KeyComboWatcher(&gKeypad->local);
    ListAdd(combos_ ? &combos_->listeners() : nullptr, static_cast<KeyComboListener*>(this));
    comboIds_[0] = combos_->Add(kComboUpDownUpRight);
    comboIds_[1] = combos_->Add(kComboLeftRightLeft);
    comboIds_[2] = combos_->Add(kComboUpUpUp);
    gKeypad->SetMode(Keypad::kLive);
    CreateSprites();
    ShowFrame();
    SetBlendMode(0);
    PlayLevelMusic(0x1f);
    StopSong();
    sm_.Start(this, kFadeUpBackgroundState);
    if (skipIntro) phase_ = 8;  // straight to the logo
}

TitleScreen::~TitleScreen() {
    ReleaseSprites();
    const bool started = startPressed_;
    listeners_.ForEach([started](void* l) {
        static_cast<TitleScreenListener*>(l)->OnTitleDone(started);
    });
    if (combos_) ListRemove(&combos_->listeners(), static_cast<KeyComboListener*>(this));
    combos_->Kill();
    ShowFrame();
}

void TitleScreen::CreateSprites() {
    pressStart_ = Sprite::Create(kPressStartSprite, ToFixed(176), ToFixed(164));
    pressStart_->SetHidden(true);
    cloudLeft_ = Sprite::Create(kTitleSprites, 0xaa00, 0x9400);
    cloudRight_ = Sprite::Create(kTitleSprites, 0x6e00, 0x9c00);
    logo_ = Sprite::Create(kTitleSprites, 0, ToFixed(160));
    splash_ = Sprite::Create(kTitleSprites, 0, 0);
    george_ = Sprite::Create(kTitleSprites, ToFixed(120), ToFixed(80));
    cloudLeft_->SetAnimation(0);
    cloudRight_->SetAnimation(1);
    logo_->SetAnimation(2);
    logo_->SetHidden(true);
    splash_->oam()->priority = 0;
    splash_->SetHidden(true);
    george_->oam()->priority = 0;
    george_->SetHidden(true);
}

void TitleScreen::ReleaseSprites() {
    ReleaseSprite(pressStart_);
    ReleaseSprite(cloudLeft_);
    ReleaseSprite(cloudRight_);
    ReleaseSprite(logo_);
    ReleaseSprite(splash_);
    ReleaseSprite(george_);
}

// Start during the logo slide: drop the slide and go to the last phase.
void TitleScreen::SkipLogoSlide() {
    cloudLeft_->SetHidden(true);
    cloudRight_->SetHidden(true);
    phase_ = 10;
    timer_ = 0;
}

// Phases 0-7 show and hide the four splash pictures (each for 3 or 2
// seconds; A or Start cuts the last three short). 8 shows the logo, 9 slides
// it up while the two halves of the title part, and 10 shows the rest and
// waits; after 7 seconds without Start the screen ends to play the demo.
void TitleScreen::Animate() {
    bool next = false;
    switch (phase_) {
        case 0: case 2: case 4: case 6:
            if (timer_ >= 60) {
                Show(splash_, true);
                splash_->SetAnimation(kSplash[phase_ / 2]);
                timer_ = 0;
                next = true;
            }
            break;
        case 1:
            if (timer_ >= 180) {
                Show(splash_, false);
                timer_ = 0;
                next = true;
            }
            break;
        case 3: case 5: case 7:
            if (timer_ >= 120 || SkipPressed()) {
                Show(splash_, false);
                if (phase_ == 7) ReleaseSprite(splash_);
                timer_ = 0;
                next = true;
            }
            break;
        case 8:
            if (timer_ >= 60) {
                Show(logo_, true);
                timer_ = 0;
                next = true;
            }
            break;
        case 9:
            if (logo_->y() <= ToFixed(2)) {
                timer_ = 0;
                ++phase_;
            } else {
                logo_->SetFixedY(logo_->y() - 0x66);
            }
            cloudLeft_->SetFixedX(cloudLeft_->x() - 0x33);
            cloudRight_->SetFixedX(cloudRight_->x() + 0x33);
            break;
        case 10:
            if (timer_ == 1) {
                ReleaseSprite(splash_);
                Show(george_, true);
                george_->SetAnimation(5);
                PlayMenuSound(0xc);
                Show(pressStart_, true);
                pressStart_->SetAnimation(1);
                Show(logo_, true);
                logo_->SetFixedY(ToFixed(2));
            }
            cloudLeft_->SetFixedX(cloudLeft_->x() - 0x33);
            cloudRight_->SetFixedX(cloudRight_->x() + 0x33);
            {
                // "Press Start" appears (1), then blinks (2).
                const SpriteOam* oam = pressStart_->oam();
                if (oam->animation == 1 && (oam->flags & Sprite::kFinished))
                    pressStart_->SetAnimation(2);
            }
            if (timer_ > 420) {
                startPressed_ = 0;
                sm_.Change(this, kTitleScreenCompletedState);
            }
            break;
        default:
            break;
    }
    if (next) ++phase_;
    ++timer_;
}

void TitleScreen::FadeUpBackgroundState_Enter() {
    gDisplay->LoadMap(1, kTitleMap, 0, 0, true);
    if (BackgroundLayer* bg = gDisplay->map.layers[1]) {
        bg->EnableAutoScrollX();
        bg->SetAutoScrollSpeedX(0x19);
    }
    RunTasks();
    gDisplay->RespawnRefresh();
    WaitForVBlank();
    PlayLevelMusic(kTitleMap);
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
}

void TitleScreen::FadeUpBackgroundState_Update() { sm_.Change(this, kDisplayTitleScreenState); }
void TitleScreen::DisplayTitleScreenState_Update() { sm_.Change(this, kWaitForStartState); }

void TitleScreen::WaitForStartState_Update() {
    Animate();
    if (Pressed(gba::KEY_START)) {
        if (phase_ == 10) {
            pressStart_->SetAnimation(0);  // the "pressed" flash
            PlayObjectSound(4);
            timer_ = 10;
        } else if (phase_ == 9) {
            SkipLogoSlide();
        }
    }
    const SpriteOam* oam = pressStart_->oam();
    if (oam->animation == 0 && (oam->flags & Sprite::kFinished)) {
        startPressed_ = 1;
        sm_.Change(this, kTitleScreenCompletedState);
    }
}

void TitleScreen::TitleScreenCompletedState_Enter() { gScreenFader->FadeToColour(30, 0); }

void TitleScreen::TitleScreenCompletedState_Update() {
    if (!gScreenFader->ColourFadeDone()) return;
    gDisplay->UnloadMap();
    Kill();
}

}  // namespace game
