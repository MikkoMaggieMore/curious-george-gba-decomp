// The save data (0x0300200c): lives, score, the level clock, the world map's
// progress and the password that encodes it; the game variables backed by
// it; and the registry of persistent objects (0x03002010).
// Hand-converted from the ROM (0x080012d8..0x08002164).
#include "game/sound.hpp"
#include "game/world.hpp"

namespace game {

namespace {
constexpr u32 kLevelCount = 14;
constexpr u32 kPasswordKey = 0xa07fbd36;

// Password bit layout (before the scramble):
//   0-6   lives - 1        7-13  checksum
//   14-27 finished levels  28-31 the open level (14: none)
u32 Lives(u32 w) { return (w & 0x7f) + 1; }
u32 Finished(u32 w) { return (w >> 14) & 0x3fff; }
u32 OpenLevelOf(u32 w) { return w >> 28; }
u32 ChecksumBits(u32 w) { return (w >> 7) & 0x7f; }

// Swap bit groups: each step exchanges the bits under `mask` with the ones
// `shift` above them.
u32 SwapBits(u32 x, u32 shift, u32 mask) {
    const u32 t = ((x >> shift) ^ x) & mask;
    return x ^ t ^ (t << shift);
}
u32 Scramble(u32 x) {
    x ^= kPasswordKey;
    x = SwapBits(x, 8, 0x0000ff00);
    x = SwapBits(x, 4, 0x00f000f0);
    x = SwapBits(x, 2, 0x0c0c0c0c);
    return SwapBits(x, 1, 0x22222222);
}
u32 Unscramble(u32 x) {
    x = SwapBits(x, 1, 0x22222222);
    x = SwapBits(x, 2, 0x0c0c0c0c);
    x = SwapBits(x, 4, 0x00f000f0);
    x = SwapBits(x, 8, 0x0000ff00);
    return x ^ kPasswordKey;
}
}  // namespace

SaveData* gSaveData = nullptr;

SaveData::SaveData() {
    clock().Set(0);
    raw_[0x84] = 0;
    raw_[0x85] = 0;
    raw_[0x91] = 0;
    reinterpret_cast<Clock*>(&raw_[0x94])->Set(0);
    raw_[0x9c] = 0;
    *reinterpret_cast<u32*>(&raw_[0xa0]) = 0;
    for (u32 i = 0xa5; i <= 0xae; ++i) raw_[i] = 0;
    *reinterpret_cast<u32*>(&raw_[0xb0]) = 0;
    *reinterpret_cast<u32*>(&raw_[0xcc]) = 0;
    *reinterpret_cast<u32*>(&raw_[0xd0]) = 0;
    NewGame();
    SetProgress(0);
}

void SaveData::NewGame() {
    raw_[1] = 0;
    set_bonus(0);
    raw_[8] = 0;
    raw_[2] = 0;
    set_field8C(0);
    for (u32 i = 0x09; i <= 0x0d; ++i) raw_[i] = 0;
    raw_[0xa5] = 0;
    set_infiniteLives(false);
    set_noDamage(false);
    raw_[0xa8] = 0;
    raw_[0] = 5;
    SetProgress(0);
    set_bonus(0);
}

void SaveData::ResetLevelProgress() {
    if (raw_[0x91] != 0) return;
    raw_[0x85] = 0;
    *reinterpret_cast<u32*>(&raw_[0x88]) = 0;
    raw_[0x9c] = 0;
    *reinterpret_cast<u32*>(&raw_[0xa0]) = 0;
}

void SaveData::TickClock() {
    if (!clockRunning()) return;
    Clock& c = clock();
    if (c.frames != 0) {
        --c.frames;
    } else if (c.seconds != 0) {
        --c.seconds;
        c.frames = 59;
    } else if (c.minutes != 0) {
        --c.minutes;
        c.seconds = 59;
        c.frames = 59;
    }
}

// Levels before `open` are played, `open` is open, the rest locked. 15
// finishes them all; 16 and up also turns on every cheat.
void SaveData::SetProgress(u32 open) {
    const bool allDone = open > 14;
    const bool cheats = open > 15;
    if (open > 14) open = 14;
    for (u32 i = 0; i < kLevelCount; ++i) raw_[0xb4 + i] = i < open ? 2 : i == open ? 1 : 0;
    if (allDone) MarkFinished(0x3fff);
    if (cheats) {
        raw_[0xa5] = 1;  // invulnerable
        set_infiniteLives(true);
        set_noDamage(true);
        set_flagA9();
    }
}

u32 SaveData::FinishedMask() const {
    u32 mask = 0;
    for (u32 i = 0; i < kLevelCount; ++i)
        if (LevelState(i) > 3) mask |= 1u << i;
    return mask;
}

bool SaveData::MarkFinished(u32 mask) {
    for (u32 i = 0; i < kLevelCount; ++i) {
        if (!(mask & (1u << i))) continue;
        if (LevelState(i) < 2) return false;
        raw_[0xb4 + i] = 4;
    }
    return true;
}

u32 SaveData::OpenLevel() const {
    for (u32 i = 0; i < kLevelCount; ++i)
        if (LevelState(i) == 1) return i;
    return kLevelCount;
}

// A CRC of the word with its checksum bits cleared, folded to 7 bits: the
// CRC modulo its number of set bits, plus one, with the parities of the
// count and the CRC in bits 6 and 5.
u16 SaveData::Checksum(u32 packed) {
    const u32 w = packed & 0xffffc07f;
    const u16 crc = Crc16(reinterpret_cast<const u8*>(&w), 4);
    u32 ones = 0;
    for (u32 i = 0; i < 32; ++i)
        if (crc & (1u << i)) ++ones;
    const u32 q = crc % ones;  // 0x08066cce: SWI 6, the remainder
    return u16(((q + 1) & 0xffff) | (ones & 1) << 6 | (crc & 1) << 5);
}

u32 SaveData::MakePassword() const {
    u32 lives = infiniteLives() ? 99 : raw_[0];
    if (lives > 99) lives = 99;
    u32 w = (lives - 1) & 0x7f;
    w |= FinishedMask() << 14;
    w |= OpenLevel() << 28;
    w |= u32(Checksum(w) & 0x7f) << 7;
    return Scramble(w);
}

// The checksum matches, the lives are 1..99, the open level is a level or
// "none", and no finished level lies beyond the open one.
bool SaveData::PasswordValid(u32 w) const {
    if (Checksum(w) != ChecksumBits(w) || Lives(w) >= 100 || OpenLevelOf(w) >= 15) return false;
    for (u32 i = 0; i < kLevelCount; ++i)
        if ((Finished(w) & (1u << i)) && OpenLevelOf(w) < i) return false;
    return true;
}

bool SaveData::LoadPassword(u32 password) {
    const u32 w = Unscramble(password);
    if (!PasswordValid(w)) return false;
    raw_[0] = u8(Lives(w) > 99 ? 99 : Lives(w));
    SetProgress(OpenLevelOf(w));
    return MarkFinished(Finished(w));
}

// In HUD modes 3 and 4 the clock starts from the level's time limit.
void SaveData::StartTimer() {
    if (field90() != 4 && field90() != 3) {
        clock().Set(0);
        return;
    }
    const u32 limit = gSession->TimeLimit();
    Clock& c = clock();
    c.minutes = u16(limit / 60);
    c.seconds = u8(limit % 60);
    c.frames = 0;
    startClock() = c;
}

u32 SaveData::Tally(u8 what) const {
    switch (what) {
    case kTallyNone: return 0;
    case kTallyTimeLimit: return gSession->TimeLimit();
    case kTallyTimeLeft: return clock().TotalSeconds();
    case kTallyTimePoints: {
        s32 used = s32(gSession->TimeLimit()) - s32(clock().TotalSeconds());
        if (used < 0) used = 0;
        return u32(used) * 10;
    }
    case kTallyBananas: return bananas();
    case kTallyBananaPoints: return bananas() * 1000u;
    case kTallyScore: return u32(score());
    case kTallyLevelTotal: return Tally(kTallyBananaPoints) + Tally(kTallyTimePoints) + u32(score());
    case kTallyBonus: return bonus();
    case kTallyGrandTotal: return Tally(kTallyLevelTotal) + bonus();
    default: return 0;
    }
}

void SaveData::MuteMusic() {
    const u8 wasOn = gMusicPlayer->enabled;
    SoundDriverStop();
    gMusicPlayer->enabled = 0;
    raw_[0xbc] = wasOn;
}

void SaveData::RestoreMusic() {
    if (raw_[0xbc] == 0) return;
    SoundDriverStart();
    gMusicPlayer->enabled = 1;
}

void SaveData::MakeDefaultRecord(u8* out) const {
    out[0] = 1;
    out[1] = 0;
    *reinterpret_cast<u32*>(out + 4) = 400000;
    for (u32 i = 0; i < 24; ++i) reinterpret_cast<u32*>(out + 8)[i] = 10000;
    out[0x68] = 0;
    out[0x69] = 0;
}

void Clock::Set(u32 total) {
    minutes = u16(total / 3600);
    const u32 rest = total - minutes * 3600u;
    seconds = u8(rest / 60);
    frames = u8(rest - seconds * 60u);
}

// ------------------------------------------------------------------ game variables
// Level data reads and writes these by number (0x0806a45c).
namespace {
u32 GetBonus() { return Save()->bonus(); }                                      // 0x08001d54
void SetBonus(u32 v) { Save()->set_bonus(s32(v) > 999999 ? 999999 : v); }      // 0x08001d78
u32 GetLives() { return Save()->infiniteLives() ? 99 : Save()->lives(); }       // 0x08001e0c
void SetLives(u32 v) { Save()->set_lives(u8((v & 0xff) > 99 ? 99 : v)); }       // 0x08001e40
u32 GetTimeLeft() { return Save()->clock().TotalSeconds(); }                    // 0x08001ebc
void SetNothing(u32) {}                                                         // 0x08001eec / 0x08001f68
u32 GetScore() { return u32(Save()->score()); }                                 // 0x08001dac
void SetScore(u32 v) { Save()->set_score(v); }                                  // 0x08001dd4
u32 GetCurrentLevel() { return Save()->currentLevel(); }                        // 0x08001ef0
void SetCurrentLevel(u32 v) { Save()->SetCurrentLevel(u8(v)); }                 // 0x08001f14
u32 GetLevelNumber() { Save(); return gSession->levelNumber(); }                // 0x08001f40 (0x0800149c)
u32 GetZero() { return 0; }                                                     // 0x08001f6c
void SetField8C(u32 v) { Save()->set_field8C(v); }                              // 0x08001f70
u32 GetFlagAB() { return Save()->flagAB(); }                                    // 0x08001cfc
void SetFlagAB(u32 v) { Save()->set_flagAB(v != 0); }                           // 0x08001d24
}  // namespace

const GameVariable kGameVariables[8] = {
    {GetBonus, SetBonus},          {GetLives, SetLives},           {GetTimeLeft, SetNothing},
    {GetScore, SetScore},          {GetCurrentLevel, SetCurrentLevel},
    {GetLevelNumber, SetNothing},  {GetZero, SetField8C},          {GetFlagAB, SetFlagAB},
};

// Not in the table.
u32 SaveField08() { return Save()->field08(); }               // 0x08001e70
void SetSaveField08(u32 v) { Save()->set_field08(u8(v)); }    // 0x08001e94

// ------------------------------------------------------------------ persistent objects
// Constructor 0x08002078 (count 0), destructor 0x080020a4. 0x080020f8 and
// 0x08002108 are the array iterator and its remove-by-swap, inlined below.
void PersistentObjects::Create() { gPersistentObjects = new PersistentObjects; }  // 0x08002084 (0x804 bytes)

void PersistentObjects::Destroy() {
    delete gPersistentObjects;
    gPersistentObjects = nullptr;
}

// Remove by moving the last entry into its place.
void PersistentObjects::Unregister(Entity* e) {
    for (s32 i = 0; i < count_; ++i) {
        if (objects_[i] != e) continue;
        objects_[i] = objects_[--count_];
        return;
    }
}

void PersistentObjects::KillAll() {
    for (s32 i = 0; i < count_; ++i) objects_[i]->Kill();
}

PersistentObjects* gPersistentObjects = nullptr;
}  // namespace game
