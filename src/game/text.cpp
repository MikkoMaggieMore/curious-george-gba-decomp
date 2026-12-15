// On-screen text objects, hand-converted from the ROM.
#include "game/text.hpp"

namespace game {

// ---------------------------------------------------------------- PlacedTextBanner
const char* const PlacedTextBanner::kTypeName = "PlacedTextBanner";

const PlacedTextBanner::SM::State PlacedTextBanner::kFallInState = {
    &PlacedTextBanner::FallInState_Enter, &PlacedTextBanner::FallInState_Update,
    &PlacedTextBanner::FallInState_Exit, "FallInState"};
const PlacedTextBanner::SM::State PlacedTextBanner::kIdleState = {
    &PlacedTextBanner::IdleState_Enter, &PlacedTextBanner::IdleState_Update,
    &PlacedTextBanner::IdleState_Exit, "IdleState"};

// Factory entry "TextBanner" (table 0x0806aaa8).
Entity* PlacedTextBanner::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedTextBanner, 0x144>())) PlacedTextBanner(type, def);
}

PlacedTextBanner::PlacedTextBanner(u16 type, const PlacedObjectDef* def)
    : Entity(type, 0, 0, 0x20),
      def_(static_cast<const PlacedTextBannerDef*>(def)),
      lifetime_(def_->lifetime),
      baseY_(def_->y) {
    flags_ |= kFlagActive;
    if (lifetime_ == 0) expires_ = false;

    const u8* text = GetText(def_->text);
    if (def_->row != 0) baseY_ = def_->row * 18 - 8;

    constexpr u16 kFontSprite = 0x35, kFont2Sprite = 0x38, kFont1Palette = 0x36;
    const u16 sprite = def_->font == 2 ? kFont2Sprite : kFontSprite;
    const u16 palette = def_->font == 1 ? kFont1Palette : sprite;

    // Lay the letters out from x = 0, then centre the line on the 240-pixel screen.
    Fixed x = 0;
    for (; *text != 0; ++text) {
        Sprite* letter = Sprite::Create(sprite, x, ToFixed(baseY_), 0, def_->priority, 0, 0);
        letter->SetAnimation(*text);
        letter->UsePaletteOf(palette);
        letters_[count_++] = letter;
        x += ToFixed(LetterWidth(letter)) - ToFixed(1);
    }
    for (s32 i = 0; i < count_; ++i) {
        letters_[i]->SetFixedX(letters_[i]->x() + ((ToFixed(240) - x) >> 1));
        if (!def_->visible) letters_[i]->SetHidden(true);
    }

    sm_.Start(this, def_->fallIn ? kFallInState : kIdleState);
}

PlacedTextBanner::~PlacedTextBanner() {
    for (s32 i = 0; i < count_; ++i)
        if (letters_[i]) letters_[i]->Release();
    count_ = 0;
}

void PlacedTextBanner::Update() {
    sm_.Update(this);
    if (expires_ && --lifetime_ == 0) Destroy();
}

void PlacedTextBanner::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgShown) {
        for (s32 i = 0; i < count_; ++i) letters_[i]->SetHidden(false);
    } else if (msg == kMsgHidden) {
        for (s32 i = 0; i < count_; ++i) letters_[i]->SetHidden(true);
    }
}

// Advance of a letter: its frame's hit-box width, or 12 pixels.
u8 PlacedTextBanner::LetterWidth(const Sprite* letter) {
    const SpriteFrame& frame = letter->CurrentFrame();
    return frame.hasHitBox ? frame.width : 12;
}

void PlacedTextBanner::Animate() {
    if (def_->wave == 0) {
        // A wobble that dies away after the drop.
        for (s32 i = 0; i < count_; ++i) {
            const s32 s = Sin(u8(frame_ * 8 + i * 16));
            letters_[i]->SetFixedY(ToFixed(baseY_) + ((s32(wobble_ >> 3) * s) >> 7));
        }
        if (wobble_ < 15) wobble_ = 0;
        if (wobble_ != 0) --wobble_;
    } else if (!expires_) {
        // A slow, steady wave.
        for (s32 i = 0; i < count_; ++i) {
            const s32 s = Sin(u8(frame_ * 5 + i * 64));
            letters_[i]->SetFixedY((baseY_ * 0x10000 + s * 6) >> 8);
        }
    } else {
        for (s32 i = 0; i < count_; ++i) letters_[i]->SetFixedY(WaveY(i));
    }
}

// Start every letter above the screen: at random heights, or in a staircase.
void PlacedTextBanner::FallInState_Enter() {
    Fixed stair = ToFixed(-16);
    for (s32 i = 0; i < count_; ++i, stair -= ToFixed(8)) {
        if (def_->wave == 0) {
            letters_[i]->SetScreenY(-16 - Random::Instance()->Range(0, 31));
        } else {
            letters_[i]->SetScreenY(FromFixed(stair));
        }
    }
}

// Drop the letters 4 pixels a frame until each reaches its place in the wave.
void PlacedTextBanner::FallInState_Update() {
    bool landed = true;
    ++frame_;
    for (s32 i = 0; i < count_; ++i) {
        const Fixed target = WaveY(i);
        Sprite* letter = letters_[i];
        letter->SetFixedY(letter->y() + ToFixed(4));
        if (letter->y() > target) {
            letter->SetFixedY(target);
        } else {
            landed = false;
        }
    }
    if (landed) sm_.Change(this, kIdleState);
}

}  // namespace game
