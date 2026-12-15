// The full-screen fader (0x02000008): three palette fade tasks, for fades to
// a colour and back, a fade from black and a one-frame flash.
// Hand-converted from the ROM (0x0800220c..0x08002530).
#include "game/display.hpp"

namespace game {

void ScreenFader::FadeToNormal(u32 frames) {
    if (!colour_) return;
    colour_->Reverse(frames);
    reversing_ = 1;
}

void ScreenFader::FadeToColour(u32 frames, Rgb15 colour) {
    EnsureColourTask();
    colour_->FadeTo(colour, frames, 0, 0x10000, true, true);
    reversing_ = 0;
}

bool ScreenFader::NormalFadeDone() const { return colour_->finished() && reversing_; }
bool ScreenFader::ColourFadeDone() const { return colour_->finished() && !reversing_; }

void ScreenFader::WaitForFade() {
    while (!colour_->finished()) {
        RunTasks();
        WaitForVBlank();
    }
}

void ScreenFader::FadeInFromBlack() {
    if (!fadeIn_) {
        fadeIn_ = PaletteFadeTask::Allocate(0);
        if (!fadeIn_) return;
    }
    fadeIn_->FadeTo(0, 45, 0, 0x8000, true, true);  // to half
}

void ScreenFader::Flash() {
    if (!flash_) {
        flash_ = PaletteFadeTask::Allocate(1);
        if (!flash_) return;
    }
    flash_->FadeTo(MakeRgb15(31, 31, 31), 1, 0, 0x10000, true, true);
    flashHold_ = 1;
}

void ScreenFader::ReleaseAll() {
    if (fadeIn_) {
        fadeIn_->Release();
        fadeIn_ = nullptr;
    }
    if (flash_) {
        flash_->Release();
        flash_ = nullptr;
    }
}

void ScreenFader::EnsureColourTask() {
    if (!colour_) colour_ = PaletteFadeTask::Allocate(3);
}

void ScreenFader::ReleaseColourTask() {
    if (!colour_) return;
    colour_->Release();
    colour_ = nullptr;
}

void ScreenFader::Update() {
    if (fadeIn_ && fadeIn_->finished()) {
        if (!fadeInHold_) {
            fadeIn_->Release();
            fadeIn_ = nullptr;
        } else {
            fadeIn_->Reverse(5);
            fadeInHold_ = 0;
        }
    }
    if (flash_ && flash_->finished()) {
        if (!flashHold_) {
            flash_->Release();
            flash_ = nullptr;
        } else {
            flash_->Reverse(50);
            flashHold_ = 0;
        }
    }
    if (colour_ && colour_->finished() && !reversing_) ReleaseAll();
}

void ScreenFader::PauseFades() {
    if (flash_) flash_->set_paused(true);
    if (fadeIn_) fadeIn_->set_paused(true);
}

void ScreenFader::ResumeFades() {
    if (flash_) flash_->set_paused(false);
    if (fadeIn_) fadeIn_->set_paused(false);
}

ScreenFader* gScreenFader = nullptr;
}  // namespace game
