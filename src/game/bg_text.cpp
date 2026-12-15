// Text and frames drawn into background tiles (0x0800d3fc..0x0800dd6a).
// Hand-converted from the ROM.
#include "game/text.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {
// Map width in tiles for each BGxCNT screen size (0x0806b03c).
const u16 kMapWidths[4] = {32, 32, 64, 64};

inline vu16& BgControl(u32 layer) {
    return *reinterpret_cast<vu16*>(gba::IO + 0x008 + layer * 2);
}
}  // namespace

TextWriter::TextWriter(u32 fontResource, u32 layer_, const Rect& r)
    : box(r), cursor{r.left, r.top}, layer(layer_),
      font(static_cast<const Font*>(GetResource(fontResource))) {}

// Glyph pixels are 4bpp words with a mask, one word per 8-pixel row of a
// column strip. When the cursor is not on a tile boundary each strip straddles
// two tiles: its left part shifted right into this tile, the rest spilling
// into the next one (drawn with the following strip).
void TextWriter::DrawGlyph(u8 c) {
    const u16 control = BgControl(layer);
    const u32 mapWidth = kMapWidths[control >> 14];
    const u32 charBase = gba::VRAM + (control & 0xc) * 0x1000;
    const u16* screen = reinterpret_cast<const u16*>(gba::VRAM + (control & 0x1f00) * 8);
    const FontGlyph& g = font->glyphs[c];
    const u32 shift = u32(cursor.x & 7) * 4;
    const s32 strips = ((s32(g.width) - 1) >> 3) + 1;
    s32 tileX = cursor.x >> 3;
    const u32* prev = nullptr;

    for (s32 i = 0; i <= strips; ++i, ++tileX) {
        const u32* cur = nullptr;
        if (i < strips) {
            cur = reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(font) + g.data +
                                               i * g.height * 8);
        }
        s32 rows = g.height;
        u32 y = u32(cursor.y);
        const u32* spill = prev;
        while (rows > 0) {
            const u16 entry = screen[mapWidth * (s32(y) >> 3) + tileX];
            vu32* line = reinterpret_cast<vu32*>(charBase + (entry & 0x3ff) * 0x20 + (y & 7) * 4);
            do {
                u32 v = *line;
                if (spill) {
                    const u32 mask = shift ? spill[0] >> (32 - shift) : 0;
                    const u32 pixels = shift ? spill[1] >> (32 - shift) : 0;
                    v = (v & ~mask) | (pixels & mask);
                    spill += 2;
                }
                if (cur) {
                    const u32 mask = cur[0];
                    v = (v & ~(mask << shift)) | ((cur[1] & mask) << shift);
                    cur += 2;
                }
                *line++ = v;
                --rows;
                ++y;
            } while (rows > 0 && (y & 7) != 0);
        }
        prev = i < strips ? reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(font) +
                                                         g.data + i * g.height * 8)
                          : nullptr;
    }
    cursor.x += s16(g.advance);
}

s32 TextWriter::Print(const char* text) {
    bool atWord = true;     // about to start a word: check that it fits
    bool lineStart = true;  // nothing drawn on this line yet
    s32 i = 0;
    while (text[i] != 0 && cursor.y <= box.bottom) {
        const u8 c = u8(text[i]);
        if (c == '\n' || c == '\r') {
            NewLine();
            atWord = lineStart = true;
            ++i;
        } else if (atWord) {
            // Width of the spaces before the next word and the word itself.
            s32 x = cursor.x;
            s32 j = i;
            while (text[j] == ' ') x += Advance(u8(text[j++]));
            while (text[j] != 0 && text[j] != ' ') x += Advance(u8(text[j++]));
            if (x <= box.right || lineStart) {
                atWord = false;
            } else {
                NewLine();
                while (text[i] == ' ') ++i;
                lineStart = atWord = true;
            }
        } else if (cursor.x + Advance(c) <= box.right) {
            DrawGlyph(c);
            if (text[i + 1] == ' ') atWord = true;
            lineStart = false;
            ++i;
        } else {
            DrawGlyph('-');
            NewLine();
            lineStart = true;
        }
    }
    return i;
}

void DrawFrame(u32 layer, s32 left, s32 top, s32 right, s32 bottom, u32 fontResource) {
    TextWriter w(fontResource, layer, {s16(left), s16(top), s16(right), s16(bottom)});
    auto put = [&w](s32 x, s32 y, u8 piece) {
        w.MoveTo({s16(x), s16(y)});
        w.DrawGlyph(piece);
    };
    const s32 x1 = right - 8, y1 = bottom - 8;
    for (s32 y = top + 8; y < y1; y += 8)
        for (s32 x = left; x < x1; x += 8) put(x, y, 4);
    for (s32 x = left + 8; x < x1; x += 8) {
        put(x, top, 3);
        put(x, y1, 5);
    }
    for (s32 y = top + 8; y < y1; y += 8) {
        put(left, y, 1);
        put(x1, y, 7);
    }
    put(left, top, 0);
    put(x1, top, 6);
    put(left, y1, 2);
    put(x1, y1, 8);
}

}  // namespace game
