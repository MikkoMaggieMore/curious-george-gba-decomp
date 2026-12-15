// The level object (0x03002024): the placed objects of the current level,
// spawned from the level data and streamed in and out around the view.
// Hand-converted from the ROM (0x080073e0..0x08008b08).
#include "gba/debug_log.hpp"
#include "game/display.hpp"
#include "game/world.hpp"

namespace game {

namespace {
constexpr s32 kCellShift = 6;  // cells are 64 x 64 pixels
constexpr u16 kNone = 0xffff;
constexpr u16 kMaxClasses = 0x400;

bool SameIgnoringCase(const char* a, const char* b) {  // inlined in MapClassStrings
    for (;; ++a, ++b) {
        char x = *a, y = *b;
        if (u8(x - 'A') < 26) x += 0x20;
        if (u8(y - 'A') < 26) y += 0x20;
        if (x != y) return false;
        if (x == 0) return true;
    }
}
}  // namespace

// ---------------------------------------------------------------- lifetime

void Level::Create() { gLevel = new Level; }

void Level::Destroy() {
    delete gLevel;
    gLevel = nullptr;
}

Level::Level() {}

Level::~Level() {
    if (begun_) End();
    for (Group& g : groups_) {
        if (g.records) TrackedFree(g.records);
    }
}

void Level::Begin(const PlacedClassEntry* classes, s32 cellsX, s32 cellsY) {
    cellsX_ = cellsX;
    cellsY_ = cellsY;
    if (begun_) return;
    classes_ = classes;
    ResetArena();
    grid_.Init();
    begun_ = 1;
    started_ = 0;
    viewLayer_ = -1;
    lastX_ = 0;
    lastY_ = 0;
}

void Level::End() {
    if (!begun_) return;
    for (u16 slot = 0; slot < 2; ++slot) DetachGroup(slot);
    // 0x08008b08: an empty hook.
    begun_ = 0;
    started_ = 0;
}

void Level::LoadGroup(u32 level, u16 group, u16 slot, bool streamed) {
    if (group == kNone) group = gLevelData->Load(level);
    DetachGroup(slot);
    levelId_ = level;
    LoadRecords(&groups_[slot], slot, level, streamed, group);
}

void Level::DetachGroup(u16 slot) {
    Group& g = groups_[slot];
    for (u32 i = 0; i < g.count; ++i) {
        if (Entity* e = g.records[i].entity) {
            ListRemove(&e->children(), static_cast<KillListener*>(this));
            e->Kill();
        }
    }
    if (g.records) TrackedFree(g.records);
    g.records = nullptr;
    g.count = 0;
    g.level = -1;
    g.spawned = 0;
}

// ---------------------------------------------------------------- loading

void* Level::AllocState(u32 size) {
    if (size == 0) return nullptr;
    void* p = arena_ + arenaUsed_;
    arenaUsed_ += size;
    return p;
}

void Level::MapClassStrings(u16* classMap) {
    __builtin_memset(classMap, 0xff, 0x800);
    const s32 count = gLevelData->ClassStringCount();
    for (s32 i = 0; i < count; ++i) {
        for (u32 c = 0; classes_[c].name; ++c) {
            const char* name = gLevelData->ClassString(i);
            if (name && SameIgnoringCase(classes_[c].name, name)) {
                classMap[gLevelData->ClassStringId(i)] = u16(c);
                break;
            }
        }
    }
}

void Level::Record::Init(u32 cls, const PlacedObjectDef* d, void* s) {
    classIndex = cls;
    state = s;
    def = d;
    entity = nullptr;
    x = d->x;
    y = d->y;
    flags = (flags & ~7) | kBit3 | kSaved | (d->streamed & 1) | (d->onDemand & 1) << 1;
}

void Level::LoadRecord(Record* r, u16 slot, u32 i, u32 level, u16 group, const u16* classMap) {
    const PlacedObjectDef* def = gLevelData->Item(i, level, group);
    if (def->sprite == kNone || def->shape == 3 || def->shape == 1) return;
    const u16 cls = classMap[def->classString];
    if (cls >= kMaxClasses) {
        char text[0x100];
        Sprintf(text,
                "A creature with class string %s, (item type [%d]: asset id [%d]) was placed "
                "that does not exist in the generation list.\n",
                gLevelData->ClassStringName(def->classString), def->shape);
        return;
    }
    const PlacedClassEntry& entry = classes_[cls];
#ifdef GAME_DEBUG_LOG
    {
        char text[96];
        Sprintf(text, "record %s #%d at %d,%d", entry.name, s32(i), s32(def->x), s32(def->y));
        gba::DebugLog(text);
    }
#endif
    void* state = AllocState(entry.stateSize ? entry.stateSize() : 0);
    if (entry.load) entry.load(def, state);
    r->Init(cls, def, state);
    if (!entry.create) return;
    if (groups_[slot].streamed) AddToGrid(r, slot, i);
    else r->flags &= ~Record::kStreamed;
}

void Level::LoadRecords(Group* g, u16 slot, u32 level, bool streamed, u16 group) {
    u16* classMap = static_cast<u16*>(TrackedAlloc(0x1000));
    MapClassStrings(classMap);
    const u32 count = gLevelData->GroupSize(level, group);
    g->streamed = streamed;
    g->level = level;
    g->groupId = group;
    if (g->records) TrackedFree(g->records);
    g->records = nullptr;
    g->count = 0;
    g->records = static_cast<Record*>(TrackedAlloc(count * sizeof(Record)));
    g->count = count;
    __builtin_memset(g->records, 0, count * sizeof(Record));
    for (u32 i = 0; i < count; ++i) LoadRecord(&g->records[i], slot, i, level, group, classMap);
    operator delete(classMap);
}

// ---------------------------------------------------------------- the grid

void Level::Grid::Init() {
    // The free list runs down from the last node.
    nodes[0].next = kNone;
    for (u32 i = 1; i < 0x200; ++i) nodes[i].next = u16(i - 1);
    free = 0x1ff;
    for (u16& b : buckets) b = kNone;
}

void Level::AddToGrid(Record* r, u16 slot, u32 index) {
    if (!(r->flags & Record::kStreamed) || !groups_[slot].streamed) return;
    const u16 n = grid_.free;
    Grid::Node& node = grid_.nodes[n];
    grid_.free = node.next;
    node.key = u16(index << 4 | (slot & 0xf));
    u16& bucket = grid_.buckets[Grid::Bucket(r->x >> kCellShift, r->y >> kCellShift)];
    node.next = bucket;
    bucket = n;
}

void Level::RemoveFromGrid(u32 index, Record* r, u16 slot) {
    u16* link = &grid_.buckets[Grid::Bucket(r->x >> kCellShift, r->y >> kCellShift)];
    while (*link != kNone) {
        Grid::Node& node = grid_.nodes[*link];
        if ((node.key >> 4) == index && (node.key & 0xf) == slot) {
            const u16 n = *link;
            *link = node.next;
            node.next = grid_.free;
            grid_.free = n;
            return;
        }
        link = &node.next;
    }
}

void Level::SpawnCell(s32 cellX, s32 cellY, const PogOffset* offset) {
    u16* link = &grid_.buckets[Grid::Bucket(cellX, cellY)];
    while (*link != kNone) {
        Grid::Node& node = grid_.nodes[*link];
        const u32 index = node.key >> 4;
        const u16 slot = node.key & 0xf;
        const Record& r = record(slot, index);
        // Buckets are shared by many cells: only objects in this cell count.
        const bool inCell = (r.x >> kCellShift) == cellX && (r.y >> kCellShift) == cellY;
        if (inCell && Spawn(index, slot, offset)) {
            const u16 n = *link;
            *link = node.next;
            node.next = grid_.free;
            grid_.free = n;
        } else {
            link = &node.next;
        }
    }
}

// ---------------------------------------------------------------- spawning

bool Level::Spawn(u32 index, u16 slot, const PogOffset* offset) {
    Record& r = record(slot, index);
    if (!r.def) return false;
    if (r.entity) return true;
    const PlacedClassEntry& entry = classes_[r.classIndex];
    if (!entry.create) return false;

    u16 x = r.x, y = r.y;
    if (offset) {
        if (offset->applyX) x = u16(offset->toX + (x - offset->fromX));
        if (offset->applyY) y = u16(offset->toY + (y - offset->fromY));
    }
    Entity* e = entry.create(u32(x) << 8, u32(y) << 8, r.def->layer, u32(r.state), u16(index), r.def);
#ifdef GAME_DEBUG_LOG
    {
        char text[96];
        Sprintf(text, "spawn %s #%d at %d,%d -> %x", entry.name, s32(index), s32(x), s32(y), u32(e));
        gba::DebugLog(text);
    }
#endif
    if (!e) return false;
    r.entity = e;

    // Entity flags: 1 stays loaded off screen, 8 can come back, 0x10 streamed.
    u32& flags = e->flags();
    if (!groups_[slot].streamed) {
        flags = (flags | 1 | 8) & ~0x10u;
    } else {
        if (!r.def->unloads) flags |= 1;
        if (r.flags & Record::kStreamed) flags |= 0x10;
        if (r.flags & Record::kOnDemand) flags |= 8;
    }
    r.flags = (r.flags & ~Record::kSaved) | ((flags & 0x40) ? 0 : Record::kSaved);
    e->setLink(slot);
    ListAdd(&e->children(), static_cast<KillListener*>(this));
    e->OnLevelLoaded();
    return true;
}

Entity* Level::FindEntity(u32 index, u16 slot) {
    bool existed = false;
    return FindOrSpawn(index, slot, &existed, false);
}

Entity* Level::FindOrSpawn(u32 index, u16 slot, bool* existed, bool reset) {
    Record& r = record(slot, index);
    if (r.entity) {
        *existed = true;
        return r.entity;
    }
    *existed = false;
    if (!(r.flags & Record::kOnDemand) && !reset) return nullptr;
    if (reset) {
        const PlacedObjectDef* def = r.def;
        r.x = def->x;
        r.y = def->y;
        r.flags = (r.flags & ~3) | (def->streamed & 1) | (def->onDemand & 1) << 1;
        auto load = classes_[r.classIndex].load;
        if (load && r.state) load(def, r.state);
    }
    if (!Spawn(index, slot, nullptr)) return nullptr;
    RemoveFromGrid(index, &r, slot);
    return r.entity;
}

const PlacedObjectDef* Level::FindDef(u32 index, u16 slot) const {
    return groups_[slot].records[index].def;
}

void Level::SpawnStarting(u16 slot) {
    Group& g = groups_[slot];
    for (u32 i = 0; i < g.count; ++i) {
        Record& r = g.records[i];
        if (r.def && r.def->startsSpawned && !r.entity && Spawn(i, slot, nullptr))
            RemoveFromGrid(i, &r, slot);
    }
}

void Level::SpawnAll(u16 slot) {
    for (u32 i = 0; i < groups_[slot].count; ++i) Spawn(i, slot, nullptr);
}

void Level::SpawnGroup(u16 slot) {
    Group& g = groups_[slot];
    g.spawned = 1;
    if (!g.streamed) {
        lastX_ = 0;
        lastY_ = 0;
        SpawnAll(slot);
    } else {
        const BackgroundLayer* bg = gDisplay->map.layers[viewLayer_];
        lastX_ = bg->ScrollX() >> 8;  // replaced by the centre just below
        lastY_ = bg->ScrollY() >> 8;
        SpawnStarting(slot);
        RegeneratePogsAtView();
    }
    started_ = 1;
}

// Entity pointer and state of an object that goes: keep what it needs to come back.
void Level::OnKilled(Entity* e) {
    Record& r = record(e->link(), e->type());
    const u32 flags = e->flags();
    u8 f = r.flags & ~(Record::kStreamed | Record::kOnDemand);
    if (flags & 8) f |= Record::kOnDemand;
    if (flags & 0x10) f |= Record::kStreamed;
    if (!(flags & 2) && !(flags & 4)) {
        // Unloaded: save its state and position, and wait in the grid.
        r.flags = (f & ~Record::kSaved) | ((flags & 0x40) ? 0 : Record::kSaved);
        e->SaveState(static_cast<u32*>(r.state));
        r.x = u16(e->GetX() >> 8);
        r.y = u16(e->GetY() >> 8);
        AddToGrid(&r, e->link(), e->type());
    } else {
        // Removed for good (or by its own choice): it does not stream back.
        f &= ~(Record::kStreamed | Record::kOnDemand);
        if (flags & 4) f = (f & ~7) | Record::kGone;
        if (!(flags & 0x20) && !(flags & 0x40)) f |= Record::kSaved;
        else f &= ~Record::kSaved;
        r.flags = f;
    }
    ListRemove(&e->children(), static_cast<KillListener*>(this));
    r.entity = nullptr;
}

// ---------------------------------------------------------------- streaming

Entity::Position Level::ViewCentre() const {
    const BackgroundLayer* bg = gDisplay->map.layers[viewLayer_];
    return {(bg->ScrollX() >> 8) + 120, (bg->ScrollY() >> 8) + 80};
}

void Level::GeneratePogs(s32 centerX, s32 centerY, s32 width, s32 height, const PogOffset* offset) {
    const s32 cellsX = (width + 63) >> kCellShift;
    const s32 cellsY = (height + 63) >> kCellShift;
    s32 x0 = (centerX >> kCellShift) - (cellsX >> 1);
    s32 y0 = (centerY >> kCellShift) - (cellsY >> 1);
    const s32 x1 = (centerX >> kCellShift) + ((cellsX + 1) >> 1);
    const s32 y1 = (centerY >> kCellShift) + ((cellsY + 1) >> 1);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    for (s32 cy = y0; cy < y1; ++cy)
        for (s32 cx = x0; cx < x1; ++cx) SpawnCell(cx, cy, offset);
}

void Level::RegeneratePogsAtView() {
    const Entity::Position c = ViewCentre();
    GeneratePogs(c.x, c.y, cellsX_ << kCellShift, cellsY_ << kCellShift);
    lastX_ = c.x;
    lastY_ = c.y;
}

void Level::StreamObjects() {
    if (!gDisplay) return;
    bool any = false;
    for (u16 slot = 0; slot < 2; ++slot) {
        const Group& g = groups_[slot];
        if (g.records && g.level != -1 && g.spawned && g.streamed) any = true;
    }
    if (!any) return;
    UnloadOutsideWindow();
    LoadEnteredCells();
}

void Level::UnloadOutsideWindow() {
    const Entity::Position c = ViewCentre();
    const s32 cx = c.x >> kCellShift, cy = c.y >> kCellShift;
    // One cell of slack round the window, in 24.8.
    const Fixed left = (cx - (cellsX_ >> 1) - 1) << 14;
    const Fixed right = (cx + ((cellsX_ + 1) >> 1) + 1) << 14;
    const Fixed top = (cy - (cellsY_ >> 1) - 1) << 14;
    const Fixed bottom = (cy + ((cellsY_ + 1) >> 1) + 1) << 14;

    Entity* gone[0x200];
    u32 count = 0;
    for (u16 slot = 0; slot < 2; ++slot) {
        Group& g = groups_[slot];
        if (!g.spawned || !g.streamed) continue;
        for (u32 i = 0; i < g.count; ++i) {
            Entity* e = g.records[i].entity;
            if (!e || e->IsDead() || (e->flags() & 1)) continue;
            const Fixed x = e->GetX(), y = e->GetY();
            if (x < left || x >= right || y < top || y >= bottom) gone[count++] = e;
        }
    }
    for (u32 i = 0; i < count; ++i) gone[i]->Kill();
}

void Level::LoadEnteredCells() {
    const Entity::Position c = ViewCentre();
    const s32 cx = c.x >> kCellShift, cy = c.y >> kCellShift;
    s32 lastCx = lastX_ >> kCellShift, lastCy = lastY_ >> kCellShift;
    const s32 left = cx - (cellsX_ >> 1), right = cx + ((cellsX_ + 1) >> 1) - 1;
    const s32 top = cy - (cellsY_ >> 1), bottom = cy + ((cellsY_ + 1) >> 1) - 1;
    // A column for each cell moved sideways, then a row for each moved up or down.
    while (lastCx < cx) {
        ++lastCx;
        for (s32 y = top; y <= bottom; ++y) SpawnCell(right, y, nullptr);
    }
    while (lastCx > cx) {
        --lastCx;
        for (s32 y = top; y <= bottom; ++y) SpawnCell(left, y, nullptr);
    }
    while (lastCy < cy) {
        ++lastCy;
        for (s32 x = left; x <= right; ++x) SpawnCell(x, bottom, nullptr);
    }
    while (lastCy > cy) {
        --lastCy;
        for (s32 x = left; x <= right; ++x) SpawnCell(x, top, nullptr);
    }
    lastX_ = c.x;
    lastY_ = c.y;
}

// ---------------------------------------------------------------- messages

void SendMessageToTargets(const TargetList* targets, Entity* sender, u32 msg) {
    const u32* ids = gLevelData->TargetIds(targets);
    for (u32 i = 0; i < targets->count; ++i) {
        if (Entity* e = gLevel->FindEntity(ids[i], sender->link())) e->HandleMessage(sender, msg);
    }
}

void SendMessageToRandomTargets(const TargetList* targets, u32 minCount, u32 maxCount,
                                Entity* sender, u32 msg) {
    s32 n = s32(targets->count);
    if (n > 32) n = 32;
    if (targets->count == 0) return;
    // Shuffle (at most 32 of) the targets...
    u32 ids[32];
    const u32* src = gLevelData->TargetIds(targets);
    for (s32 i = 0; i < n; ++i) ids[i] = src[i];
    for (s32 i = 0; i < n; ++i) {
        const s32 j = Random::Instance()->Range(0, n - 1);
        const u32 t = ids[i];
        ids[i] = ids[j];
        ids[j] = t;
    }
    // ...and message between minCount and maxCount of the ones that exist.
    if (s32(maxCount) < s32(minCount)) maxCount = minCount;
    s32 want = Random::Instance()->Range(0, s32(maxCount - minCount)) + s32(minCount);
    if (want > n) want = n;
    s32 sent = 0;
    for (s32 i = 0; i < n && sent < want; ++i) {
        if (Entity* e = gLevel->FindEntity(ids[i], sender->link())) {
            e->HandleMessage(sender, msg);
            ++sent;
        }
    }
}

Level* gLevel = nullptr;
}  // namespace game
