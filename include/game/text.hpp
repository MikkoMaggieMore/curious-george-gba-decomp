// On-screen text objects. Hand-converted from the ROM; see src/game/text.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/sprite.hpp"

namespace game {

// ------------------------------------------------------------------ background text
// A proportional bitmap font resource: the line height, then a 12-byte record
// per character code.
struct FontGlyph {
    u16 height;    // pixel rows
    u16 width;     // pixels
    u16 advance;   // pixels the cursor moves on
    u16 pad;
    u32 data;      // from the font's start: per 8-pixel column strip, height
                   // rows of {mask, pixels} 4bpp words
};
struct Font {
    u32 lineHeight;
    FontGlyph glyphs[256];
};

// Draws text straight into the tiles of a background layer (0x0800d8c4..
// 0x0800dd6a; see src/game/bg_text.cpp), word-wrapped inside a box.
struct TextWriter {
    struct Point { s16 x, y; };
    struct Rect { s16 left, top, right, bottom; };

    TextWriter(u32 fontResource, u32 layer, const Rect& box);  // 0x0800d8c4
    // 0x0800d8e8: draw a string, wrapping at word ends (a word too long for a
    // line is split with a '-'); stops at the end or below the box. Returns
    // the number of characters used.
    s32 Print(const char* text);
    void DrawGlyph(u8 c);  // 0x0800da70: at the cursor, then advance it
    u16 Advance(u8 c) const { return font->glyphs[c].advance; }  // 0x0800dd48
    void MoveTo(const Point& p) { cursor = p; }                  // 0x0800dd64
    void NewLine() { cursor.y += s16(font->lineHeight); cursor.x = box.left; }

    Rect box;           // +0x00
    Point cursor;       // +0x08
    u32 layer;          // +0x0c background 0-3
    const Font* font;   // +0x10
};

// 0x0800d3fc: fill a box on a background layer with the 3x3 frame pieces of a
// font (characters 0-8, by column: 0 top left, 1 left, 2 bottom left, 3 top,
// 4 middle, 5 bottom, 6 top right, 7 right, 8 bottom right), 8 pixels each.
void DrawFrame(u32 layer, s32 left, s32 top, s32 right, s32 bottom, u32 fontResource);

// PlacedTextBanner (0x08023334..0x08023ce0, 0x144 bytes; factory "TextBanner"):
// a line of text, one sprite per letter, centred on the screen. The letters
// can drop in from above, then bob in a wave. It can remove itself after a
// number of frames.
//   kMsgShown / kMsgHidden  show / hide every letter
struct PlacedTextBannerDef : PlacedObjectDef {
    u8  priority;      // +0x14
    u8  pad15[3];
    u32 font;          // +0x18 0, 1 (other palette) or 2
    u16 lifetime;      // +0x1c frames; 0 stays
    u8  fallIn;        // +0x1e
    u8  visible;       // +0x1f
    u32 text;          // +0x20 string id
    u8  y;             // +0x24 pixels
    u8  row;           // +0x25 if set, y = row * 18 - 8
    u8  wave;          // +0x26 0: one wobble that settles; else a gentle steady wave
};

class PlacedTextBanner : public Entity {
 public:
    static constexpr u32 kMaxLetters = 48;

    GAME_PLACED_CLASS(PlacedTextBanner)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08023354
    PlacedTextBanner(u16 type, const PlacedObjectDef* def);                         // 0x08023394
    ~PlacedTextBanner() override;                                                   // 0x0802366c
    void Update() override;                                                         // 0x080236dc
    const char* GetStateName() const override { return sm_.name(); }                // 0x08023cc0
    void HandleMessage(Entity* sender, u32 msg) override;                           // 0x0802377c

 private:
    static u8 LetterWidth(const Sprite* letter);  // 0x080237f4
    void Animate();                               // 0x0802383c
    Fixed WaveY(s32 letter) const {
        return ToFixed(baseY_) + ((Sin(u8(frame_ * 8 + letter * 16)) * 5) >> 7);
    }

    void FallInState_Enter();          // 0x080239b4
    void FallInState_Update();         // 0x08023a44
    void FallInState_Exit() { wobble_ = 40; }  // 0x08023c8c
    void IdleState_Enter() { Animate(); }      // 0x08023c98
    void IdleState_Update() { ++frame_; Animate(); }  // 0x08023ca4
    void IdleState_Exit() {}           // 0x08023cbc

    using SM = StateMachine<PlacedTextBanner>;
    static const SM::State kFallInState, kIdleState;

    const PlacedTextBannerDef* def_;     // +0x2c
    Sprite* letters_[kMaxLetters] = {};  // +0x30
    s32 count_ = 0;                      // +0xf0
    u32 unknownF4_ = 0;                  // +0xf4
    u32 lifetime_;                       // +0xf8
    u32 unknownFc_ = 0;                  // +0xfc
    s32 baseY_;                          // +0x100 pixels
    u32 frame_ = 0;                      // +0x104
    u32 wobble_ = 0;                     // +0x108 amplitude, decays
    bool expires_ = true;                // +0x10c
    SM sm_;                              // +0x110
};

}  // namespace game
