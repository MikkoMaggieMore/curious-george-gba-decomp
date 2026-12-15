// Text in a mode-4 (8 bits per pixel, 240x160) bitmap (0x08061be4..0x08061ec8).
// The debug console draws with the second; the first is never called.
//
// The font: +0x000 one glyph number per character, +0x100 u16 offsets (from
// the font) of each glyph's mask rows, +0x300 u16 glyph width in pixels,
// +0x302 u16 height, +0x308 fixed 32-byte glyphs (8 rows of 4 pixels).
// Positions are counted in halfwords (two pixels), 120 to a line.
#include "game/engine.hpp"

namespace game {

namespace {
constexpr u32 kLine = 120;              // halfwords per line
constexpr u32 kScreen = kLine * 160;    // 0x4b00

inline u16 Half(const u8* p, u32 off) { return *reinterpret_cast<const u16*>(p + off); }
}

// 0x08061be4, never called: the fixed 4-pixel glyphs, stored without masking
// or bounds checks. '\n' starts a new line at the column of the first.
void DrawFixedText(const void* fontData, const char* text, u32 x, u32 y, u8 colour, void* bitmap) {
    const u8* font = static_cast<const u8*>(fontData);
    u32 c4 = colour | colour << 8 | colour << 16 | u32(colour) << 24;
    if (!*text) return;
    u32 lineStart = (x >> 1) + y * kLine;
    u32 p = lineStart;
    u16 height = Half(font, 0x302);
    do {
        u8 c = u8(*text++);
        if (c == '\n') {
            lineStart += height * kLine;
            p = lineStart;
            continue;
        }
        const u32* glyph = reinterpret_cast<const u32*>(font + 0x308 + font[c] * 32);
        u8* dst = static_cast<u8*>(bitmap) + p * 2;
        for (u32 row = 0; row < height; ++row, dst += 2 * kLine) *reinterpret_cast<u32*>(dst) = *glyph++ & c4;
        p += Half(font, 0x300) >> 1;
    } while (*text);
}

// 0x08061d14: masked glyphs (each u16 of a row a 2-pixel mask), clipped at
// the end of the screen; wraps to the next line when a glyph would cross
// the right edge, and on '\n'.
void DrawBitmapText(const void* fontData, const char* text, u32 x, u32 y, u16 color, void* bitmap) {
    const u8* font = static_cast<const u8*>(fontData);
    u16* out = static_cast<u16*>(bitmap);
    u8 colour = u8(color);
    u32 c2 = colour << 8 | colour;
    u32 p = (x >> 1) + y * kLine;
    u32 lineStart = p - p % kLine;
    u32 width = Half(font, 0x300) >> 1;  // halfwords
    u32 height = Half(font, 0x302);
    u32 lineStep = height * kLine;
    while (u8 c = u8(*text)) {
        ++text;
        if (c == '\n') {
            lineStart += lineStep;
            p = lineStart;
            continue;
        }
        const u16* g = reinterpret_cast<const u16*>(font + Half(font, 0x100 + font[c] * 2));
        u32 end = p + width;
        u32 q = p;
        for (u32 rows = height; rows; --rows) {
            for (u32 n = width; n; --n, ++q) {
                if (q > kScreen) goto clipped;
                u16 m = *g++;
                out[q] = u16((out[q] & ~m) | (m & c2));
            }
            q += kLine - width;
        }
    clipped:
        p = end;
        if (end + width > lineStart + kLine) {
            lineStart += lineStep;
            p = lineStart;
        }
    }
}

}  // namespace game
