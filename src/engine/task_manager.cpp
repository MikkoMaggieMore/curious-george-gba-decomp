// The task manager inside the task list (0x08063480..0x08063a54) and the
// fixed-size block pool (0x08063a54..0x08063b28). The original functions take
// the task list's +4; here they take the list.
#include "game/display.hpp"

namespace game {

// The system task (0x5c bytes, src/engine with 0x08066ce4..): four range
// lists at +0x14, +0x20, +0x3c and +0x48.
void SystemTaskRun(TaskList* list, Task* task);                         // 0x08067004
bool SetUpSystemTask(TaskList* list, Task* task, u16 lists01, u16 lists23);  // 0x08066ce4
void StartSystemTask(TaskList* list);                                    // 0x08067088
// 0x08066cd8 -> IWRAM 0x03002df8 (ARM): copy `blocks` 32-byte blocks.
void CopyBlocks32(const void* src, void* dst, u32 blocks);

namespace {
TaskList::Table* MakeTable(u32 capacity) {
    u32 size = capacity * 4 + 4;
    auto* t = static_cast<TaskList::Table*>(HeapAlloc(size));
    MemFill(t, 0, size);
    t->capacity = u16(capacity);
    return t;
}

void ReleaseRangeList(TaskList::RangeList* r) {  // 0x08063768
    r->capacity = 0;
    HeapFree(r->entries);
}

// 0x080637e4
void FreeRangeLists(TaskList* list) {
    TaskList::RangeLists* t = list->rangeLists;
    for (u32 i = 0; i < t->count; ++i) ReleaseRangeList(t->lists[i]);
    HeapFree(t);
}

// 0x0806369c: removes the tasks in table order while Remove shifts the table
// down, so it frees every other task and then the stale slots past the end.
void RemoveAllTasks(TaskList* list) {
    TaskList::Table* t = list->table;
    u32 n = t->count;
    for (u32 i = 0; i < n; ++i) list->Remove(t->tasks[i]);
    HeapFree(t);
}

// 0x0806397c: restart this frame's palettes from the loaded ones.
void ResetPalettes(TaskList* list) {
    CopyBlocks32(list->basePalette, list->palette, 16);
    CopyBlocks32(list->baseSpritePalette, list->spritePalette, 16);
}

// 0x08063904: copy the 16-colour rows whose mask bits are set.
void CopyRows(volatile void* dst, const u16* src, u32 mask) {
    u32 d = reinterpret_cast<u32>(dst), s = reinterpret_cast<u32>(src);
    for (mask &= 0xffff; mask; mask >>= 1, d += 0x20, s += 0x20)
        if (mask & 1) CopyBlocks32(reinterpret_cast<const void*>(s), reinterpret_cast<void*>(d), 1);
}
}  // namespace

// 0x08063718: give a range list `capacity` entries and register it.
bool AddRangeList(TaskList* list, TaskList::RangeList* r, u16 capacity) {
    if (!capacity) return true;
    void* entries = nullptr;
    TaskList::RangeLists* t = list->rangeLists;
    u32 count = t->count;
    if (count < t->capacity) {
        entries = HeapAlloc(capacity * 8u);
        r->entries = static_cast<TaskList::RangeList::Entry*>(entries);
        if (!entries) {
            r->capacity = 0;
        } else {
            r->capacity = capacity;
            t->lists[count] = r;
            ++t->count;
        }
    }
    return entries != nullptr;
}

// 0x080637b0
void InitRangeLists(TaskList* list, u16 capacity) {
    u32 size = capacity * 4u + 4;
    auto* t = static_cast<TaskList::RangeLists*>(HeapAlloc(size));
    MemFill(t, 0, size);
    t->capacity = capacity;
    list->rangeLists = t;
}

void ClearRangeList(TaskList::RangeList* r) { r->used = 0; }  // 0x08063778

// 0x08063780: append a pair; the bound lets one entry past the end through.
bool PushRange(TaskList::RangeList* r, u16 a, u16 b) {
    u32 used = r->used;
    if (used > r->capacity) return false;
    r->entries[used].a = a;
    r->entries[used].b = b;
    ++r->used;
    return true;
}

// 0x08063480: a zeroed task of `size` bytes, after the tasks of the same or
// higher priority; null when the table is full or the heap is.
Task* TaskList::Add(u32 size, void (*callback)(TaskList*, Task*), u32 priority) {
    u32 count = table->count;
    if (count >= table->capacity) return nullptr;
    Task* task = static_cast<Task*>(HeapAlloc(size));
    if (!task) return nullptr;
    MemFill(task, 0, size);
    task->callback = callback;
    task->flags = u16((task->flags & 3) | priority << 2);
    u32 pos = 0;
    while (pos < count && priority <= u32(table->tasks[pos]->flags >> 2)) ++pos;
    for (u32 i = count; i > pos; --i) {
        table->tasks[i] = table->tasks[i - 1];
        ++table->tasks[i]->index;
    }
    task->index = u16(pos);
    table->tasks[pos] = task;
    ++table->count;
    return task;
}

// 0x0806359c
bool InitTasks(TaskList* list, u16 capacity) {
    list->table = MakeTable(capacity);
    list->system = list->Add(0x5c, &SystemTaskRun, 0x80);
    SetUpSystemTask(list, list->system, 0x10, 0x10);
    StartSystemTask(list);
    return true;
}

void TaskList::Remove(Task* task) {  // 0x080635f0
    u32 last = table->count - 1;
    for (u32 i = task->index; i < last; ++i) {
        table->tasks[i] = table->tasks[i + 1];
        --table->tasks[i]->index;
    }
    --table->count;
    HeapFree(task);
}

// 0x08063850: the four 256-colour palettes (cleared), 16 range lists, 10
// tasks; everything dirty.
void InitTaskManager(TaskList* list) {
    MemFill(reinterpret_cast<u8*>(list) + 4, 0, 0x24);
    list->basePalette = static_cast<u16*>(HeapAlloc(0x200));
    list->palette = static_cast<u16*>(HeapAlloc(0x200));
    list->baseSpritePalette = static_cast<u16*>(HeapAlloc(0x200));
    list->spritePalette = static_cast<u16*>(HeapAlloc(0x200));
    MemFill(list->basePalette, 0, 0x200);
    MemFill(list->palette, 0, 0x200);
    MemFill(list->baseSpritePalette, 0, 0x200);
    MemFill(list->spritePalette, 0, 0x200);
    InitRangeLists(list, 0x10);
    InitTasks(list, 10);
    list->bgDirty = 0xffff;
    list->objDirty = 0xffff;
    list->flags |= 1;
}

void ShutdownTaskManager(TaskList* list) {  // 0x080638d4
    HeapFree(list->basePalette);
    HeapFree(list->palette);
    HeapFree(list->baseSpritePalette);
    HeapFree(list->spritePalette);
    FreeRangeLists(list);
    RemoveAllTasks(list);
}

// 0x08063938: unless a task is writing the shadows (flags bits 1-2), copy
// the dirty rows of both palettes to palette RAM.
void TaskList::Flush() {
    u8 f = flags;
    if (!(f & 1) || (f & 6)) return;
    if (bgDirty) {
        CopyRows(reinterpret_cast<volatile void*>(0x05000000), palette, bgDirty);
        bgDirty = f & 6;  // 0
    }
    if (objDirty) {
        CopyRows(reinterpret_cast<volatile void*>(0x05000200), spritePalette, objDirty);
        objDirty = f & 6;
    }
}

// 0x0806399c (through 0x08063a48): free released tasks and run the others.
// The palettes are reset from the loaded ones before the first task runs,
// or once at the end when none ran.
void RunTaskManager(TaskList* list) {
    TaskList::Table* t = list->table;
    u32 count = t->count;
    bool ran = false;
    for (s32 i = 0; i < s32(count); ++i) {
        Task* task = t->tasks[i];
        if (task->flags & 2) {
            list->Remove(task);
            --i;
            --count;
        } else if (task->flags & 1) {
            list->flags |= 2;
            if (!ran) ResetPalettes(list);
            task->callback(list, task);
            ran = true;
        }
    }
    if (!ran) {
        list->flags |= 2;
        ResetPalettes(list);
    }
    list->flags &= ~6;
}

// ---------------------------------------------------------------------------
// BlockPool

// 0x08063a54: blockSize * count bytes after an 8-byte header, zeroed by DMA
// when asked.
BlockPool* BlockPool::Create(u32 blockSize, u32 count, bool clear) {
    u32 size = count * blockSize + 8;
    BlockPool* p = static_cast<BlockPool*>(HeapAlloc(size));
    if (clear) {
        volatile u32 zero = 0;
        REG_DMA3SAD = reinterpret_cast<u32>(&zero);
        REG_DMA3DAD = reinterpret_cast<u32>(p);
        REG_DMA3CNT = 0x85000000 | (size >> 2);  // 32-bit, fixed source
    }
    p->blockSize = u16(blockSize);
    p->count = u16(count);
    p->Reset();
    return p;
}

void BlockPool::Destroy() { HeapFree(this); }  // 0x08063ab0

void BlockPool::Reset() {  // 0x08063abc
    u8* b = reinterpret_cast<u8*>(this) + 8;
    for (u32 n = count; n > 1; --n, b += blockSize) *reinterpret_cast<void**>(b) = b + blockSize;
    *reinterpret_cast<void**>(b) = nullptr;
    free = reinterpret_cast<u8*>(this) + 8;
}

void* BlockPool::Alloc() {  // 0x08063af4
    void** b = static_cast<void**>(free);
    if (b) free = *b;
    return b;
}

void BlockPool::Free(void* block) {  // 0x08063b14
    *static_cast<void**>(block) = free;
    free = block;
}

// ---------------------------------------------------------------------------
// The system task (0x08066ce4..0x0806718c): two faders that blend palette
// ranges towards a colour, one for the background palette, one for the
// sprites'. Each has a list of palette ranges and a list of ranges in its
// colour array (here the task's single colour). The sprite bank wakes the
// sprite fader whenever it loads a palette, so new palettes get the blend.

namespace {
struct SystemFader {                    // 0x28 bytes
    u32 up;                             // +0x00 1: position up to `steps`; 0: down
    const u16* colours;                 // +0x04
    TaskList::RangeList palette;        // +0x08 its flag: running
    TaskList::RangeList colourRanges;   // +0x14
    u16 total;                          // +0x20 position at full colour
    u16 steps;                          // +0x22
    u16 position;                       // +0x24
    u16 unknown_26;
};

struct SystemTask : Task {              // 0x5c bytes
    u16 colour;                         // +0x08
    u16 unknown_a;
    SystemFader fader[2];               // +0x0c background, +0x34 sprites
};

// 256 / n (the table at 0x080665f8).
u32 Inverse(u32 n) { return reinterpret_cast<const u8*>(0x080665f8)[n]; }

// The palette ranges of `palette` towards the colours, by position / total
// (256ths; a total of 0 means position is already in 256ths). Returns the
// 16-colour rows it touched; the row mask is computed as (n << n) - 1
// where (1 << n) - 1 was meant.
u16 Blend(SystemFader* f, u16* palette) {  // 0x08066e60
    if (f->palette.flag != 1) return 0;
    u32 scale = Inverse(f->total) * f->position;
    if (scale == 0) scale = u32(f->position) << 8;
    u16 dirty = 0;
    u32 ci = 0;
    for (u32 pi = 0; pi < f->palette.used; ++pi) {
        const auto& from = f->colourRanges.entries[ci];
        u32 c = from.a;
        u32 cEnd = u16(from.a + from.b);
        const auto& range = f->palette.entries[pi];
        u32 end = u16(range.a + range.b);
        u32 n = (range.b + 16u) >> 4;
        dirty = u16(dirty | ((n << n) - 1) << (range.a >> 4));
        for (u32 i = range.a; i < end; i = u16(i + 1)) {
            u32 target = f->colours[c];
            u32 cur = palette[i];
            s32 r = target & 31, g = (target & 0x3e0) >> 5, b = (target & 0x7c00) >> 10;
            s32 dr = r - s32(cur & 31);
            s32 dg = s32((target & 0x3e0) - (cur & 0x3e0)) >> 5;
            s32 db = s32((target & 0x7c00) - (cur & 0x7c00)) >> 10;
            r -= s32(scale * dr) >> 8;
            g -= s32(scale * dg) >> 8;
            b -= s32(scale * db) >> 8;
            palette[i] = u16(b << 10 | g << 5 | r);
            c = u16(c + 1);
            if (c == cEnd) c = 0;
        }
        ci = u16(ci + 1);
        if (ci == f->colourRanges.used) ci = 0;
    }
    return dirty;
}

// One step of the position; false (and stopped) at the end.
bool StepFader(SystemFader* f) {  // 0x08066fcc
    if (f->up == 1) {
        if (f->position < f->steps) {
            ++f->position;
            f->palette.flag = 1;
            return true;
        }
    } else if (s32(f->position) > s32(f->total) - s32(f->steps)) {
        --f->position;
        f->palette.flag = 1;
        return true;
    }
    f->palette.flag = 0;
    return false;
}

void ClearFaderRanges(SystemTask* t) {  // 0x08066dd8
    ClearRangeList(&t->fader[0].palette);
    ClearRangeList(&t->fader[0].colourRanges);
    ClearRangeList(&t->fader[1].palette);
    ClearRangeList(&t->fader[1].colourRanges);
}

void SetFaderSpan(SystemTask* t, u16 total, u16 steps) {  // 0x08066d60: and start the task
    t->fader[0].total = total;
    t->fader[1].total = total;
    t->fader[0].steps = steps;
    t->fader[1].steps = steps;
    t->flags |= 1;
}

// Small set-up helpers: the colours each fader blends towards, and one more
// range on each of its lists.
void SetBackgroundColours(SystemTask* t, u16* c) { t->fader[0].colours = c; }  // 0x08066d80
void SetSpriteColours(SystemTask* t, u16* c) { t->fader[1].colours = c; }      // 0x08066d84
void AddBackgroundRange(SystemTask* t, u16 a, u16 b) {  // 0x08066d88
    PushRange(&t->fader[0].palette, a, b);
}
void AddBackgroundColourRange(SystemTask* t, u16 a, u16 b) {  // 0x08066d9c
    PushRange(&t->fader[0].colourRanges, a, b);
}
void AddSpriteRange(SystemTask* t, u16 a, u16 b) {  // 0x08066db0
    PushRange(&t->fader[1].palette, a, b);
}
void AddSpriteColourRange(SystemTask* t, u16 a, u16 b) {  // 0x08066dc4
    PushRange(&t->fader[1].colourRanges, a, b);
}
}  // namespace

// Room for range lists: `lists01` entries for the palette lists, `lists23`
// for the colour lists.
bool SetUpSystemTask(TaskList* list, Task* task, u16 lists01, u16 lists23) {  // 0x08066ce4
    SystemTask* t = static_cast<SystemTask*>(task);
    u8 a = AddRangeList(list, &t->fader[0].palette, lists01);
    u8 b = AddRangeList(list, &t->fader[0].colourRanges, lists01);
    u8 c = AddRangeList(list, &t->fader[1].palette, lists23);
    u8 d = AddRangeList(list, &t->fader[1].colourRanges, lists23);
    return (a & b & c & d) != 0;
}

// Both faders over the whole palette (0..255) with the task's colour.
void StartSystemTask(TaskList* list) {  // 0x08067088
    SystemTask* t = static_cast<SystemTask*>(list->system);
    ClearFaderRanges(t);
    SetBackgroundColours(t, &t->colour);
    AddBackgroundRange(t, 0, 0x100);
    AddBackgroundColourRange(t, 0, 1);
    SetSpriteColours(t, &t->colour);
    AddSpriteRange(t, 0, 0x100);
    AddSpriteColourRange(t, 0, 1);
}

// Each frame: blend both palettes and keep running while a fader moves.
void SystemTaskRun(TaskList* list, Task* task) {  // 0x08067004
    SystemTask* t = static_cast<SystemTask*>(task);
    list->bgDirty = Blend(&t->fader[0], list->palette);
    u8 moving = StepFader(&t->fader[0]);
    list->objDirty = Blend(&t->fader[1], list->spritePalette);
    moving |= StepFader(&t->fader[1]);
    t->flags = u16((t->flags & ~1) | (moving & 1));
}

// The rest are unused.
// 0x08066e00, 0x08066e18, 0x08066e30, 0x08066e48 (unused): clear the
// palette lists, the colour lists, the background pair or the sprite pair.
void ClearSystemPaletteRanges(Task* task) {
    SystemTask* t = static_cast<SystemTask*>(task);
    ClearRangeList(&t->fader[0].palette);
    ClearRangeList(&t->fader[1].palette);
}
void ClearSystemColourRanges(Task* task) {
    SystemTask* t = static_cast<SystemTask*>(task);
    ClearRangeList(&t->fader[0].colourRanges);
    ClearRangeList(&t->fader[1].colourRanges);
}
void ClearSystemBackgroundRanges(Task* task) {
    SystemTask* t = static_cast<SystemTask*>(task);
    ClearRangeList(&t->fader[0].palette);
    ClearRangeList(&t->fader[0].colourRanges);
}
void ClearSystemSpriteRanges(Task* task) {
    SystemTask* t = static_cast<SystemTask*>(task);
    ClearRangeList(&t->fader[1].palette);
    ClearRangeList(&t->fader[1].colourRanges);
}

void WaitForSystemFade(TaskList* list, Task* task) {  // 0x08067058
    SystemTask* t = static_cast<SystemTask*>(task);
    while (t->fader[0].palette.flag == 1) {
        WaitForVBlank();
        RunTaskManager(list);  // 0x08063a48
    }
    while (t->fader[1].palette.flag == 1) {
        WaitForVBlank();
        RunTaskManager(list);
    }
}

// From the colour (position total) down by `steps`.
void FadeFromColour(TaskList* list, u16 colour, u16 total, u16 steps) {  // 0x080670d8
    SystemTask* t = static_cast<SystemTask*>(list->system);
    SetFaderSpan(t, total, steps);
    t->fader[0].position = total;
    t->fader[1].position = total;
    MemCopy(&t->colour, &colour, 2);  // 0x08050f2c
    StartSystemTask(list);
    t->fader[0].up = 0;
    t->fader[1].up = 0;
    t->fader[0].palette.flag = 1;
    t->fader[1].palette.flag = 1;
}

// From the palette up towards the colour, `steps` steps.
void FadeToColour(TaskList* list, u16 colour, u16 total, u16 steps) {  // 0x08067130
    SystemTask* t = static_cast<SystemTask*>(list->system);
    SetFaderSpan(t, total, steps);
    t->fader[0].position = 0;
    t->fader[1].position = 0;
    MemCopy(&t->colour, &colour, 2);
    StartSystemTask(list);
    t->fader[0].up = 1;
    t->fader[1].up = 1;
    t->fader[0].palette.flag = 1;
    t->fader[1].palette.flag = 1;
}

u32 FadeLevel(const Task* task) {  // 0x0806717c: the background fader, in 256ths
    const SystemTask* t = static_cast<const SystemTask*>(task);
    return Inverse(t->fader[0].total) * t->fader[0].position;
}

}  // namespace game
