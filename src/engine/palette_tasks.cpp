// Palette fades (0x0805f248..0x0805f688) and colour cycles
// (0x0805f688..0x0805fb1c): tasks in the task list that rework the palette
// shadows once a frame.
#include "game/display.hpp"
#include "game/sprite.hpp"

namespace game {

s32 BiosDiv(s32 num, s32 den);  // 0x08067190: SWI 6
s32 BiosMod(s32 num, s32 den);  // 0x08066cce: SWI 6, remainder

namespace {
inline u32 R(u32 c) { return c & 0x1f; }
inline u32 G(u32 c) { return (c & 0x3e0) >> 5; }
inline u32 B(u32 c) { return (c & 0x7c00) >> 10; }

// a + level * (b - a) / 256 for each component.
inline u16 Mix(u32 a, u32 b, s32 level) {
    return u16(((R(a) + (level * s32(R(b) - R(a)) >> 8)) & 0x1f) |
               (((G(a) + (level * s32(G(b) - G(a)) >> 8)) << 5) & 0x3e0) |
               (((B(a) + (level * s32(B(b) - B(a)) >> 8)) << 10) & 0x7c00));
}
}  // namespace

// ---------------------------------------------------------------------------
// PaletteFadeTask

PaletteFadeTask::PaletteFadeTask() { UpdateState(); }  // 0x0805f248

PaletteFadeTask* PaletteFadeTask::Allocate(u8 priority) {
    void* p = gTasks->Add(sizeof(PaletteFadeTask), &PaletteFadeTask::Run, priority);
    return p ? new (p) PaletteFadeTask : nullptr;
}

void PaletteFadeTask::FadeTo(Rgb15 colour, u32 frames, s32 from, s32 to, bool sprites, bool background) {  // 0x0805f278
    mode_ = 0;
    sprites_ = sprites;
    background_ = background;
    from_ = from;
    level_ = from;
    to_ = to;
    colour_ = colour;
    Restart(frames);
}

void PaletteFadeTask::FadeFrom(u32 resource, u32 frames, s32 from, s32 to, bool sprites, bool background) {  // 0x0805f2a0
    mode_ = 1;
    sprites_ = sprites;
    background_ = background;
    from_ = from;
    level_ = from;
    to_ = to;
    resource_ = resource;
    Restart(frames);
}

void PaletteFadeTask::Restart(u32 frames) {  // 0x0805f2c8
    if (frames == 0) {
        step_ = 0;
        level_ = to_;
    } else {
        step_ = BiosDiv(to_ - level_, s32(frames));
    }
    UpdateState();
}

void PaletteFadeTask::Reverse(u32 frames) {  // 0x0805f2f4
    s32 from = from_;
    from_ = to_;
    to_ = from;
    Restart(frames);
}

// Finished once there is nothing left to step; the palette needs work while
// it runs or while the level is not 0.
void PaletteFadeTask::UpdateState() {  // 0x0805f308
    finished_ = step_ == 0 || level_ == to_;
    bool changed = !finished_ || level_ != 0;
    flags = (flags & ~kChanged) | (changed ? kChanged : 0);
}

void PaletteFadeTask::Run(TaskList* list, Task* task) { static_cast<PaletteFadeTask*>(task)->Tick(list); }  // 0x0805f354

void PaletteFadeTask::Tick(TaskList* list) {  // 0x0805f368
    if (paused_ || (flags & kRelease)) {
        list->bgDirty = 0xffff;
        list->objDirty = 0xffff;
        return;
    }
    if (!finished_) {
        level_ += step_;
        bool past = step_ < 0 ? level_ < to_ : level_ > to_;
        if (past) level_ = to_;
    }
    UpdateState();
    if (!(flags & kChanged)) return;

    if (mode_ == 0) {
        // The target colour scaled by the level.
        s32 l = level_ >> 8;
        u32 c = colour_;
        Rgb15 scaled = Rgb15((l * R(c) >> 8) | ((l * G(c) >> 8) << 5) | ((l * B(c) >> 8) << 10));
        if (background_) {
            BlendTowards(list->palette, scaled);
            list->bgDirty = 0xffff;
        }
        if (!sprites_) return;
        BlendTowards(list->spritePalette, scaled);
    } else if (mode_ == 1) {
        if (background_) {
            BlendFromResource(list->palette);
            list->bgDirty = 0xffff;
        }
        if (!sprites_) return;
        BlendFromResource(list->spritePalette);
    } else {
        return;
    }
    list->objDirty = 0xffff;
}

// Every colour scaled by (1 - level) plus the scaled target (no clamping).
void PaletteFadeTask::BlendTowards(u16* palette, Rgb15 colour) {  // 0x0805f464
    s32 keep = 0x100 - (level_ >> 8);
    for (u32 i = 0; i < 256; ++i) {
        u32 c = palette[i];
        palette[i] = u16(((keep * R(c) >> 8) + R(colour)) | (((keep * G(c) >> 8) + G(colour)) << 5) |
                         (((keep * B(c) >> 8) + B(colour)) << 10));
    }
}

// Towards the palette a sprite resource uses (from the palette resource 3).
// The source rows are taken in reverse order, as the ROM does.
void PaletteFadeTask::BlendFromResource(u16* palette) {  // 0x0805f534
    s32 level = level_ >> 8;
    SpriteBank* bank = gSpriteManager->bank;
    u32 first = bank ? bank->PaletteIndex(u16(resource_), 0) : 0;  // 0x08063eba
    const u8* res = static_cast<const u8*>(GetResource(3));
    u32 base = reinterpret_cast<u32>(res) + *reinterpret_cast<const u16*>(res + 6) + 2;
    if (base & 3) base += 2;
    for (u32 row = 0; row < 16; ++row) {
        const u16* src = reinterpret_cast<const u16*>(base + first * 32 + (15 - row) * 32);
        u16* dst = palette + row * 16;
        for (u32 i = 0; i < 16; ++i) dst[i] = Mix(dst[i], src[i], level);
    }
}

// ---------------------------------------------------------------------------
// PaletteCycleTask

PaletteCycleTask::PaletteCycleTask() {}  // 0x0805f688

PaletteCycleTask* PaletteCycleTask::Allocate() {  // 0x0805f688
    void* p = gTasks->Add(sizeof(PaletteCycleTask), &PaletteCycleTask::Run, 4);
    return p ? new (p) PaletteCycleTask : nullptr;
}

void PaletteCycleTask::Start(u32 period, u32 row, u32 count) {  // 0x0805f6a0
    blend_ = 0;
    step_ = BiosDiv(0x1000000, s16(period) << 8);
    count_ = count;
    row_ = row;
    offset_ = 0;
    target_ = 2;
    running_ = 1;
    flags |= 1;
}

void PaletteCycleTask::StartOnSprites(u32 period, u32 row, u32 count) {  // 0x0805f6e0
    Start(period, row, count);
    target_ = 1;
}

void PaletteCycleTask::Run(TaskList* list, Task* task) { static_cast<PaletteCycleTask*>(task)->Tick(list); }  // 0x0805f720

void PaletteCycleTask::Tick(TaskList* list) {  // 0x0805f734
    u16 rowBit = u16(1u << (row_ & 0xff));
    if (paused_ || (flags & (1u << 1))) {
        list->bgDirty |= rowBit;
        list->objDirty |= rowBit;
    }
    u16* base = nullptr;
    if (target_ == 2) {
        list->bgDirty |= rowBit;
        base = list->palette;
    } else if (target_ == 1) {
        list->objDirty |= rowBit;
        base = list->spritePalette;
    }
    u16* pal = base + row_ * 16;
    u32 n = count_;
    s32 level = blend_ >> 8;

    // Blend each colour towards the next; the last towards the first.
    u16 first = pal[1];
    for (u32 i = 1; i + 1 < n; ++i) pal[i] = Mix(pal[i], pal[i + 1], level);
    pal[n - 1] = Mix(pal[n - 1], first, level);

    // Rotate by the offset (entries 1..n-1; index 0 is skipped on wrap).
    if (offset_ != 0) {
        u16 copy[16];
        for (u32 i = 1; i < n; ++i) copy[i] = pal[i];
        u32 k = offset_ + 1;
        if (k == n) k = 1;
        for (u32 i = 1; i < n; ++i) {
            pal[i] = copy[k];
            k = BiosMod(k + 1, n);
            if (k == 0) k = 1;
        }
    }

    blend_ += step_;
    if (blend_ > 0x10000) {
        blend_ -= 0x10000;
        offset_ = BiosMod(offset_ + 1, n);
    }
}

}  // namespace game
