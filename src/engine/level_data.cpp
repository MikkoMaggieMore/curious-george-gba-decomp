// The text banks (0x080612b4..0x080612f8), the level data reader
// (0x080612f8..0x08061430) and an unused box-overlap list
// (0x0806147c..0x08061814).
#include "game/world.hpp"

namespace game {

namespace {
inline u32 Word(const u8* p, u32 off) { return *reinterpret_cast<const u32*>(p + off); }
}

// ---------------------------------------------------------------------------
// Text banks (0x0200097c, 8 bytes): a resource of {u32 count; u32 offsets[]}.

struct TextBanks {
    TextBanks() : data(nullptr) {}  // 0x080612b4
    ~TextBanks() {}                 // 0x080612bc
    u32 unknown_0;
    const u8* data;  // +4
};
TextBanks* gTextBanks;  // 0x0200097c

static u32 TextCountOf(const u8* d) { return Word(d, 0); }                // 0x08061284
static u32 TextOffset(const u8* d, u32 i) { return Word(d, 4 + i * 4); }  // 0x08061288

u32 TextCount() { return TextCountOf(gTextBanks->data); }  // 0x08061294

const u8* GetText(u32 id) {  // 0x080612a0
    const u8* d = gTextBanks->data;
    return d + TextOffset(d, id);
}

bool SelectTextBank(u32 bank) {  // 0x080612d4: keeps the old one if missing
    const u8* d = static_cast<const u8*>(GetResource(bank));
    if (d) gTextBanks->data = d;
    return d != nullptr;
}

void* MakeTextBanks() { return gTextBanks = new TextBanks; }

// ---------------------------------------------------------------------------
// Level data

LevelData* gLevelData;  // 0x020004f4

void* MakeLevelDataTable() { return gLevelData = new LevelData; }
void SetLevelDataBank(u32 bank) { gLevelData->SelectBank(bank); }

void LevelData::SelectBank(u32 resource) { data = static_cast<const u8*>(GetResource(resource)); }  // 0x08061318
u32 LevelData::Field10() const { return Word(data, 0x10); }  // 0x08061334
const u8* LevelData::Block14(u32 i) const { return data + Word(data, Word(data, 0x14) + i * 4); }  // 0x0806133c
u32 LevelData::Field18() const { return Word(data, 0x18); }  // 0x0806134c
const u8* LevelData::Block(u32 i) const { return data + Word(data, Word(data, 0x1c) + i * 4); }  // 0x08061354
u32 LevelData::LevelCount() const { return Word(data, 0x20); }  // 0x08061364

namespace {
inline u32 LevelEntry(const u8* d, u32 level) { return Word(d, 0x24) + level * 12; }
}

u32 LevelData::LevelField4(u32 level) const { return Word(data, LevelEntry(data, level) + 4); }  // 0x0806136c
u16 LevelData::Load(u32 level) { return u16(Word(data, LevelEntry(data, level))); }  // 0x08061380

u32 LevelData::GroupSize(u32 level, u16 group) {  // 0x08061394
    u32 groups = Word(data, LevelEntry(data, level) + 8);
    return Word(data, groups + group * 8);
}

const PlacedObjectDef* LevelData::Item(u32 i, u32 level, u16 group) {  // 0x080613b4
    u32 groups = Word(data, LevelEntry(data, level) + 8);
    u32 items = Word(data, groups + group * 8 + 4);
    return reinterpret_cast<const PlacedObjectDef*>(data + Word(data, items + i * 4));
}

s32 LevelData::ClassStringCount() { return s32(Word(data, 0x28)); }  // 0x080613e0
const char* LevelData::ClassString(s32 i) {  // 0x080613e8
    return reinterpret_cast<const char*>(data + Word(data, Word(data, 0x2c) + i * 4));
}
const char* LevelData::ClassStringName(u32 classString) { return reinterpret_cast<const char*>(data + classString); }  // 0x080613f8
s32 LevelData::ClassStringId(s32 i) { return s32(Word(data, Word(data, 0x2c) + i * 4)); }  // 0x08061400

const u32* LevelData::TargetIds(const TargetList* list) {  // 0x08061418
    if (list->count == 0) return nullptr;
    return reinterpret_cast<const u32*>(data + list->ids);
}

const u32* ResolveTargetIds(const TargetList* list) { return gLevelData->TargetIds(list); }
const void* FindLevelData(u32 id) { return gLevelData->Block(id); }

// 0x08061430..0x0806147a are small hand-written helpers nobody calls: wait on
// a status bit, add a value to an array of u16, store into the interrupt table
// (0x0300299c), and push / pop a word (0x0806146c / 0x08061478).

// ---------------------------------------------------------------------------
// A list of boxes with callbacks, tested for overlaps (never used).

struct BoxEntry {
    s16 left, top, right, bottom;  // +0x00
    u32 unknown_8;
    u32 arg;                       // +0x0c
    void (*fn)(BoxEntry* self, u32 arg, BoxEntry* other, u32 otherArg);  // +0x10
};

struct BoxList {
    BoxEntry* entries;  // +0
    u16 count;          // +4
    u16 capacity;       // +6
    u16 highWater;      // +8
};

BoxList* NewBoxList(u16 capacity) {  // 0x0806147c
    BoxList* l = static_cast<BoxList*>(HeapAlloc(12));  // 0x08063300
    BoxEntry* e = static_cast<BoxEntry*>(HeapAlloc(capacity * sizeof(BoxEntry)));
    if (l && e) {
        l->entries = e;
        l->capacity = capacity;
        l->count = 0;
        l->highWater = 0;
        return l;
    }
    if (l) HeapFree(l);  // 0x080633cc
    if (e) HeapFree(e);
    return nullptr;
}

void DeleteBoxList(BoxList* l) {  // 0x080614c4
    if (!l) return;
    if (l->entries) HeapFree(l->entries);
    HeapFree(l);
}

void PushBox(BoxList* l, const BoxEntry* box, u32 arg, void (*fn)(BoxEntry*, u32, BoxEntry*, u32)) {  // 0x080614e4
    BoxEntry* e = &l->entries[l->count++];
    e->left = box->left;
    e->top = box->top;
    e->right = box->right;
    e->bottom = box->bottom;
    e->unknown_8 = box->unknown_8;
    e->arg = arg;
    e->fn = fn;
}

u16 BoxCount(const BoxList* l) { return l->count; }        // 0x080617c0
u16 BoxHighWater(const BoxList* l) { return l->highWater; }  // 0x080617c4
void ClearBoxes(BoxList* l) { l->count = 0; }             // 0x080617c8

bool BoxesOverlap(const BoxEntry* a, const BoxEntry* b) {  // 0x080617d0
    return a->top <= b->bottom && a->bottom >= b->top && a->left <= b->right && a->right >= b->left;
}

// Every overlapping pair hears about the other (each side's callback), then
// the list is cleared. The ROM sorts the boxes by their left edge in a heap
// on the stack and sweeps across them; the pairs it reports are the same.
void ResolveBoxes(BoxList* l) {  // 0x08061510
    if (l->highWater < l->count) l->highWater = l->count;
    for (u32 i = 0; i < l->count; ++i) {
        for (u32 j = i + 1; j < l->count; ++j) {
            BoxEntry* a = &l->entries[i];
            BoxEntry* b = &l->entries[j];
            if (!BoxesOverlap(a, b)) continue;
            if (a->fn) a->fn(a, a->arg, b, b->arg);
            if (b->fn) b->fn(b, b->arg, a, a->arg);
        }
    }
    ClearBoxes(l);
}

// Call the callback of every box overlapping `box` with (box, arg, entry).
void QueryBoxes(BoxList* l, BoxEntry* box, u32 arg) {  // 0x08061758
    for (u32 i = 0; i < l->count; ++i) {
        BoxEntry* e = &l->entries[i];
        if (BoxesOverlap(e, box)) e->fn(box, arg, e, 0);
    }
}

}  // namespace game
