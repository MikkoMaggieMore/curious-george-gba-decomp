// Portrait (0x0800decc..0x0800e114) and an unused debug text screen
// (0x0800e114..0x0800e5d6). Hand-converted from the ROM.
#include "game/dialogue.hpp"
#include "game/display.hpp"
#include "game/text.hpp"
#include "game/world.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {
constexpr Fixed kOffScreen = 0x7800;  // 120 pixels
constexpr Fixed kStep = 0x500;        // 5 pixels a frame
}  // namespace

Portrait::Portrait(Fixed x, Fixed y, u8 speaker, u32 resource, s32 frameSprite, bool slides)
    : x_(x), y_(y), slides_(slides), leaving_(false), speaker_(speaker) {
    SetSpeaker(resource, speaker_);
    if (frameSprite != -1) {
        frame_ = Sprite::Create(u16(frameSprite), x, y, false);
        frame_->oam()->layer = 1;
        frame_->oam()->priority = 1;
    }
}

Portrait::~Portrait() {
    ReleaseSprite();
    if (frame_) {
        frame_->Release();
        frame_ = nullptr;
    }
}

void Portrait::ReleaseSprite() {
    if (sprite_) {
        sprite_->Release();
        sprite_ = nullptr;
    }
}

bool Portrait::Slide() {
    if (!sprite_) return true;
    const Fixed x = sprite_->x();
    Fixed target = x_;
    if (leaving_) target = OnLeft() ? x_ - kOffScreen : x_ + kOffScreen;
    // Moving out of the screen on the left side, or into place from the right,
    // is a step left; the other two are a step right.
    const bool left = leaving_ == OnLeft();
    if (left ? target < x : x < target) {
        sprite_->SetFixedX(x + (left ? -kStep : kStep));
        return false;
    }
    sprite_->SetFixedX(target);
    if (leaving_) {
        leaving_ = false;
        speaker_ = 12;
    }
    return true;
}

// A new picture (resource -1 for none); a sliding portrait starts off screen.
void Portrait::SetSpeaker(u32 resource, u8 speaker) {
    if (resource == resource_) return;
    speaker_ = speaker;
    resource_ = resource;
    ReleaseSprite();
    if (resource == 0xffffffff) return;
    Fixed x = x_;
    if (slides_) x = OnLeft() ? x - kOffScreen : x + kOffScreen;
    sprite_ = Sprite::Create(u16(resource), x, y_, false);
    sprite_->oam()->layer = 1;
    sprite_->oam()->priority = 8;
}

void Portrait::Talk() { if (sprite_) sprite_->SetAnimation(1); }
void Portrait::Idle() { if (sprite_) sprite_->SetAnimation(0); }
void Portrait::SetPose(u8 animation) { if (sprite_) sprite_->SetAnimation(animation); }

// ------------------------------------------------------------------ debug text test
// Nothing in the ROM calls these: a text-system test that draws a frame and a
// sample sentence on a noise-coloured background, and while it is up lets
// Select pause every object on a list of its own.
namespace {
ObjectList* gSelectListeners;  // 0x03002068

ObjectList* NewObjectList() {  // 0x0800e114 on an 8-byte block
    return new ObjectList;
}

// 0x0800e400: background 0 alone, every tile solid colour 15 of its own
// 16-colour row, and the 256 colours filled with a scrambled sequence.
void SetUpTestScreen() {
    gScreenFader->FadeToNormal(30);
    gScreenFader->WaitForFade();
    REG_DISPCNT = 0x1140;  // mode 0, BG0 and sprites, 1D sprite tiles
    *reinterpret_cast<vu16*>(gba::IO + 0x08) = 0x1f00;  // BG0CNT: map at 0xf800
    *reinterpret_cast<vu16*>(gba::IO + 0x10) = 0;       // BG0HOFS
    *reinterpret_cast<vu16*>(gba::IO + 0x12) = 0;       // BG0VOFS
    vu32* tiles = reinterpret_cast<vu32*>(gba::VRAM);
    for (u32 i = 0; i < 0x800 * 8; ++i) tiles[i] = 0xffffffff;
    vu16* map = reinterpret_cast<vu16*>(gba::VRAM + 0xf800);
    for (u16 i = 0; i < 0x400; ++i) map[i] = i;
    u16 colour = 0x5429;
    u16* palette = gTasks->palette;
    for (u32 i = 0; i < 0x100; ++i) {
        palette[i] = (palette[i] & 0x8000) | (colour & 0x7fff);
        const u16 next = u16(colour + 0x7213);
        colour = u16((next >> 9) | (next << 7));
    }
    gTasks->bgDirty = 0xffff;
}

// 0x0800e1dc, an interrupt handler: Select pauses every listener (the list
// walk is a function of its own here, 0x0800e204).
void CheckSelect() {
    if (AnyKey(gKeypad->local.pressed, gba::KEY_SELECT)) {
        gSelectListeners->ForEach([](void* o) { static_cast<EngineObject*>(o)->Pause(); });
    }
}
}  // namespace

void CreateSelectListeners() { gSelectListeners = NewObjectList(); }  // 0x0800e12c

void DestroySelectListeners() {  // 0x0800e148
    delete gSelectListeners;
    gSelectListeners = nullptr;
}

void ShowTextTest() {  // 0x0800e16c
    SetUpTestScreen();
    DrawFrame(0, 2, 2, 108, 108, 6);
    TextWriter w(5, 0, {10, 10, 100, 100});
    w.Print("This is some sample text to output - yes, that's right, I am simply "
            "rambling on to test out the system");
    AddInterruptHandler(CheckSelect, 2, 0);
}

void HideTextTest() { RemoveInterruptHandler(CheckSelect); }  // 0x0800e1c8

}  // namespace game
