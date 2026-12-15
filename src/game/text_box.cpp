// The dialogue text box and the VRAM tile borrowing it uses
// (0x0800e600..0x0800f4aa). Hand-converted from the ROM.
#include "game/dialogue.hpp"
#include "game/display.hpp"
#include "game/text.hpp"
#include "gba/hardware.hpp"

namespace game {

// 0x08063eba on the sprite resource table: the palette slot of a resource.
u16 SpritePaletteIndex(u16 resource);

namespace {
// Speaker icons drawn left of the text (0x0806b134): none in this build.
const s32 kSpeakerIcons[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
// Map entries for each BGxCNT screen size (0x0806b164).
const s32 kMapEntries[4] = {0x400, 0x800, 0x800, 0x1000};

constexpr s32 kUnits = 0x800;  // 32-byte tiles in the 64 KiB of background VRAM

inline vu16& BgReg(u32 offset) { return *reinterpret_cast<vu16*>(gba::IO + offset); }

struct UsedTiles {
    u8 bits[kUnits / 8] = {};
    bool test(s32 u) const { return (bits[u >> 3] >> (u & 7)) & 1; }
    void set(s32 u) { bits[u >> 3] |= u8(1 << (u & 7)); }
};
}  // namespace

// ------------------------------------------------------------------ VramTiles
void VramTiles::Reserve(s32 capacity) {
    if (tiles_) {
        TrackedFree(tiles_);
        tiles_ = nullptr;
        count_ = 0;
        capacity_ = 0;
    }
    tiles_ = static_cast<u16*>(TrackedAlloc(u32(capacity) * 2));
    capacity_ = capacity;
    count_ = 0;
}

void VramTiles::Allocate(s32 needed, bool wantScreen) {
    Reserve(needed);
    const u16 dispcnt = REG_DISPCNT;
    UsedTiles used;

    // Everything the enabled layers use: their maps and every tile the maps name.
    for (u32 layer = 0; layer < 4; ++layer) {
        if (!((dispcnt >> (layer + 8)) & 1)) continue;
        const u16 control = BgReg(0x08 + layer * 2);
        const s32 entries = kMapEntries[(control & 0xc000) >> 14];
        const s32 mapOffset = (control & 0x1f00) * 8;
        const s32 charUnit = (control & 0xc) * 0x80;
        const s32 mapUnit = mapOffset >> 5;
        for (s32 i = 0; i < (entries * 2) >> 5; ++i) used.set(mapUnit + i);
        const u16* map = reinterpret_cast<const u16*>(gba::VRAM + mapOffset);
        for (s32 i = 0; i < entries; ++i) used.set(((map[i] & 0x3ff) + charUnit) & 0x7ff);
    }

    if (wantScreen) {
        // A 2 KiB screen block with nothing in it, from block 31 down.
        for (s32 block = 31; block >= 0; --block) {
            bool free = true;
            for (s32 i = 0; i < 64 && free; ++i) free = !used.test(block * 64 + i);
            if (free) {
                SetScreenBlock(block);
                break;
            }
        }
        // (With no free block the ROM marks the 64 units before VRAM.)
        if (screenBlock_ >= 0)
            for (s32 i = 0; i < 64; ++i) used.set(screenBlock_ * 64 + i);
    }

    // Free tiles in each 16 KiB character block; a layer can reach two of them.
    s32 free[4] = {};
    for (s32 u = 0; u < kUnits; ++u)
        if (!used.test(u)) ++free[u >> 9];
    s32 block = -1;
    if (free[0] + free[1] >= needed) block = 0;
    else if (free[1] + free[2] >= needed) block = 1;
    else if (free[2] + free[3] >= needed) block = 2;
    SetCharBlock(block);

    for (u32 t = 0; count_ < needed; ++t)
        if (!used.test((block * 0x200 + s32(t)) & 0x7ff)) Push(u16(t));
}

// ------------------------------------------------------------------ TextBox
TextBox::TextBox(u8 noIcon, u8 unknown09) : unknown09_(unknown09), noIcon_(noIcon) {}

TextBox::~TextBox() {
    if (savedPalette_) {
        delete[] savedPalette_;
        savedPalette_ = nullptr;
    }
}

s32 TextBox::BoxY(u8 placement, s32 height) {
    s32 y = 4;
    switch (placement) {
    case 3: case 4: case 5: y = (160 - height) >> 1; break;
    case 6: case 7: case 8: y = 152 - height; break;
    default:                break;
    }
    return y < 0 ? 0 : y;
}

void TextBox::Layout(u8 speaker, u8 placement, Box* box, TextArea* text) {
    box->x = BoxX(placement, box->width);
    box->y = BoxY(placement, box->height);
    text->left = box->x + 18;
    text->top = box->y + 4;
    text->right = box->x + box->width - 8;
    text->bottom = box->y + box->height - 8;
    if (noIcon_ || speaker == 0 || kSpeakerIcons[speaker] < 0) return;

    if (icon_) {
        icon_->Release();
        icon_ = nullptr;
    }
    icon_ = Sprite::Create(u16(kSpeakerIcons[speaker]), text->left << 8, text->top << 8, false);
    icon_->oam()->layer = 0;
    icon_->oam()->priority = 0;
    icon_->SetHidden(true);
    // Centred on the text area, then the text starts right of it.
    const s32 y = ((text->bottom - text->top - icon_->FrameHeight()) >> 1) + 4 + text->top;
    icon_->SetScreenY(y);
    icon_->SetHidden(false);
    const u16 width = icon_->FrameWidth();
    text->left += width ? width : 32;
    text->left += 2;
}

const u16* TextBox::IconPalette() const {
    const u16 slot = SpritePaletteIndex(u16(iconSheet_));
    const u8* palettes = static_cast<const u8*>(GetResource(3));
    u32 p = reinterpret_cast<u32>(palettes) + *reinterpret_cast<const u16*>(palettes + 6) + 2;
    if (p & 3) p += 2;
    return reinterpret_cast<const u16*>(p + slot * 0x20);
}

// Point background 3 at a free screen block, fill it with a blank tile and lay
// the box's tiles over it, saving what those tiles held. The text then uses
// colours 1-15 of background palette 0, taken from the icon sheet's palette.
void TextBox::BorrowTiles(const Box& box) {
    s32 x0 = box.x >> 3, x1 = (box.x + box.width) >> 3;
    s32 y0 = box.y >> 3, y1 = (box.y + box.height) >> 3;
    if (x1 < x0) { const s32 t = x0; x0 = x1; x1 = t; }
    if (y1 < y0) { const s32 t = y0; y0 = y1; y1 = t; }
    const s32 boxTiles = (x1 - x0 + 1) * (y1 - y0 + 1);
    const s32 needed = boxTiles + 1;  // and one blank tile for the rest

    VramTiles vram;
    vram.Allocate(needed, true);
    BgReg(0x0e) = u16(((vram.screenBlock() << 8) & 0x1f00) | ((vram.charBlock() << 2) & 0xc));
    BgReg(0x1c) = 0;  // BG3HOFS
    BgReg(0x1e) = 0;  // BG3VOFS

    saved_ = static_cast<SavedTile*>(TrackedAlloc(u32(needed) * sizeof(SavedTile)));
    savedCount_ = needed;
    for (s32 i = 0; i < needed; ++i) {
        const u32 unit = (vram.tile(i) + vram.charBlock() * 0x200) & 0x7ff;
        u32* tile = reinterpret_cast<u32*>(gba::VRAM + unit * 0x20);
        saved_[i].address = tile;
        __builtin_memcpy(saved_[i].data, tile, 0x20);
        for (s32 w = 0; w < 8; ++w) tile[w] = 0;
    }

    vu16* map = reinterpret_cast<vu16*>(gba::VRAM + vram.screenBlock() * 0x800);
    for (s32 i = 0; i < 0x400; ++i) map[i] = vram.tile(boxTiles);
    s32 k = 0;
    for (s32 row = y0; row <= y1; ++row)
        for (s32 col = x0; col <= x1; ++col) map[row * 32 + col] = vram.tile(k++);

    savedPalette_ = new u16[16];
    const u16* colours = IconPalette();
    if (gTasks && colours) {
        for (s32 i = 1; i < 16; ++i) {
            savedPalette_[i] = gTasks->basePalette[i];
            gTasks->basePalette[i] = colours[i];
        }
        gTasks->bgDirty = 0xffff;
        RunTasks();
        gTasks->bgDirty = 0xffff;
    }
}

// 0x0800e68c
u32 TextBox::Show(const char* text, u8 speaker, u8 placement, s32 width, s32 height,
                  u32 frameFont, u32 iconSheet) {
    iconSheet_ = iconSheet;
    Box box = {0, 0, width, height};
    TextArea area;
    Layout(speaker, placement, &box, &area);
    box.height = 48;
    Layout(speaker, placement, &box, &area);
    BorrowTiles(box);
    if (speaker == 9) area.left = 64;
    else DrawFrame(3, box.x + 8, box.y, box.x + box.width, box.y + box.height, frameFont);

    TextWriter w(5, 3, {s16(area.left), s16(area.top), s16(area.right - 1), s16(area.bottom - 1)});
    const u32 used = u32(w.Print(text));
    DrawSprites();
    RunTasks();
    REG_DISPCNT |= 0x800;  // background 3 on
    shown_ = 1;
    return used;
}

void TextBox::Clear() {
    if (icon_) {
        icon_->Release();
        icon_ = nullptr;
    }
    REG_DISPCNT &= ~0x800;
    if (saved_) {
        for (s32 i = 0; i < savedCount_; ++i)
            __builtin_memcpy(saved_[i].address, saved_[i].data, 0x20);
        TrackedFree(saved_);
        saved_ = nullptr;
    }
    if (gTasks) {
        for (s32 i = 1; i < 16; ++i) gTasks->palette[i] = savedPalette_[i];
        gTasks->bgDirty |= 1;
    }
    if (savedPalette_) {
        delete[] savedPalette_;
        savedPalette_ = nullptr;
    }
    shown_ = 0;
}

}  // namespace game
