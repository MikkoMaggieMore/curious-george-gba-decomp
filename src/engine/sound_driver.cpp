// The sound driver (0x08064c00..0x08065cf8, mixers in IWRAM at 0x03002ce4
// and 0x03002d88): a software mixer for the two direct-sound FIFOs and a
// four-effect-family tracker for the music. Timer 0 clocks the FIFOs; timer
// 1 interrupts every 256 samples (SoundDriverTimer restarts the FIFO DMA on
// the double buffer), and once a frame SoundDriverUpdate steps the song and
// mixes the next 256 samples.
//
// The music pack (resource 'MUSC'): +4, +8 and +0xc offsets of the song
// table, the instrument table and the sound-effect table. Instruments and
// sound effects share one 12-byte record. A song is a module: +4 order count,
// +6 channel count, +8 the orders (u16 offsets of patterns in the song);
// patterns are 64 rows of 4-byte cells {effect << 4, instrument, note,
// parameter}.
//
// Sound effects play on the effect player's channels and are named by
// handles: serial | id << 24, the id indexing a table of 16 handle slots.
#include "game/engine.hpp"
#include "game/sound.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {

// An instrument or sound effect (12 bytes).
struct Instrument {
    u32 loopsAndOffset;  // low byte: times the loop plays (0: forever); upper 24 bits: signed
                         // offset of the samples (s8) from this record
    u16 length;          // +4 in pairs of samples
    u8  finetune;        // +6 (0-15)
    u8  volume;          // +7 default (0-64)
    u16 loopStart;       // +8 in pairs
    u16 loopLength;      // +0xa in pairs (one pair or less: no loop)
};

// A mixer channel (0x40 bytes).
struct Channel {
    u8  flags;         // +0x00 bit 0 on (not paused), bit 2 playing
    u8  portaSpeed;    // +0x01 tone portamento (effects: the sound number)
    u8  note;          // +0x02 note * 2
    s8  vibratoPos;    // +0x03
    s8  tremoloPos;    // +0x04
    u8  vibratoSpeed;  // +0x05
    u8  vibratoDepth;  // +0x06
    u8  tremoloSpeed;  // +0x07
    u8  tremoloDepth;  // +0x08
    u8  waveforms;     // +0x09 vibrato (low nibble), tremolo (high)
    u8  loops;         // +0x0a loops left (0: forever)
    u8  slot;          // +0x0b index in its player
    u8  effect;        // +0x0c the cell's first byte
    u8  param;         // +0x0d
    u8  unknown_0e[2];
    u8  volume;        // +0x10 0-64
    u8  unknown_11[7];
    u16 noteIndex;     // +0x18 byte offset in the period table (note * 2 + finetune * 144)
    u16 period;        // +0x1a sets the pitch (effects: 0x1e0)
    u16 targetPeriod;  // +0x1c the note's period
    u16 retrigger;     // +0x1e position for E9x (set by 9xx)
    u16 priority;      // +0x20 mixing order (effects: the caller's argument)
    u16 unknown_22;
    SoundHandle handle;      // +0x24
    u32 position;            // +0x28 in samples, 17.15 fixed point
    u32 loopLength;          // +0x2c samples
    const s8* samples;       // +0x30
    u32 loopStart;           // +0x34
    u32 length;              // +0x38
    const Instrument* instrument;  // +0x3c
};
static_assert(sizeof(Channel) == 0x40, "Channel");

constexpr u8 kOn = 1u << 0;
constexpr u8 kPlaying = 1u << 2;

// Free channel slots: a ring of indices.
struct FreeSlots {
    u8 head, tail, mask;
    u8 slots[1];
};

// A set of channels mixed together (the music's, or the sound effects').
struct Player {
    u8  flags;          // +0 bit 0 on
    u8  channelCount;   // +1
    u8  mixDivisor;     // +2 voices it expects at once (scales its volume)
    u8  unknown_3;
    u8  volume;         // +4 0-64
    u8  unknown_5[7];
    FreeSlots* free;    // +0xc
    Channel channels[1];  // +0x10
};

// The song being played (0x1c bytes, driver +0x3c).
struct Music {
    u8  flags;         // +0x00 bit 0 playing, 1 a pattern break waits, 2 a jump waits, 3 loaded
    u8  orderCount;    // +0x01
    u8  order;         // +0x02
    u8  tick;          // +0x03
    u8  patternDelay;  // +0x04
    u8  speed;         // +0x05 ticks a row
    u8  row;           // +0x06
    u8  breakRow;      // +0x07
    u8  unknown_8;
    u8  loopCount;     // +0x09 E6x
    u16 rowOffset;     // +0x0a of the next row, in the song
    u16 jumpOffset;    // +0x0c Bxx target or the E60 loop start
    u16 unknown_e;
    const u8* song;    // +0x10
    const u8* cell;    // +0x14
    Player* player;    // +0x18
};

constexpr u8 kMusicPlaying = 1u << 0;
constexpr u8 kBreak = 1u << 1;
constexpr u8 kJump = 1u << 2;
constexpr u8 kLoaded = 1u << 3;

// Handles for the sound effects (driver +0x58).
struct HandlePool {
    u32 serial;
    u8  count;         // +4 free ids
    u8  free[16];      // +5 a stack
    u8  unknown_15[3];
    struct Entry {
        u32 handle;
        u8  used;
        u8  slot;      // channel of the effect player
        u16 unknown_6;
    } entries[16];     // +0x18
};

// What the mixer does this frame (driver +0xf0): voices in priority order.
struct MixState {
    s8* buffer;        // the double buffers: FIFO A at +0, FIFO B at +0x200
    u32 half;          // 0x100 samples a frame
    // The list: 4-byte nodes {key, next}; a node's `next` also indexes the
    // voice inserted with it. Node 0 starts as the sentinel 0xffff.
    u32 list[32];      // +8
    struct Voice {     // +0x88, at 3 * a node offset
        u8  flags;     // bit 0 loops, bit 1 FIFO B (odd channels)
        u8  unknown_1;
        u16 volume;
        Channel* channel;
        u32 step;      // samples per output sample, 17.15
    } voices[32];
};

struct SoundDriver {
    u8  flags;          // +0x00 bit 0 started, bit 2 a mixed buffer waits for the timer
    u8  fifos;          // +0x01 which FIFOs got voices (bit 0 A, bit 1 B)
    u8  rate;           // +0x02 step numerator (pitch = rate << 16 / period)
    u8  unknown_3;
    u16 timer0;         // +0x04 reload: the sample rate
    u16 timer2;         // +0x06 reload: 256 samples
    u8  masterVolume;   // +0x08 0-64
    u8  unknown_9[7];
    u32 magic;          // +0x10 'MUSC'
    u32 unknown_14;
    u32 frame;          // +0x18 frames mixed (bit 0 picks the buffer half)
    const u8* songs;        // +0x1c
    const u8* instruments;  // +0x20
    const u8* effects;      // +0x24 [0] count, records from +4
    u32 unknown_28;
    Music* music;           // +0x2c
    Player* effectPlayer;   // +0x30
    HandlePool* handles;    // +0x34
    MixState* mix;          // +0x38
    Music musicState;       // +0x3c
    HandlePool handlePool;  // +0x58
    MixState mixState;      // +0xf0
};
static_assert(sizeof(SoundDriver) == 0x2f8, "SoundDriver");

constexpr u32 kMagic = 0x4353554d;  // 'MUSC'

SoundDriver* gSoundDriver;        // 0x03001f04
IWRAM_BSS s8 gMixBuffer[0x428];   // 0x03001adc

// Per rate: timer 0 and timer 2 reloads (0x08065344) and the step numerator
// (0x0806534c): 12.8 kHz and 15.3 kHz, a buffer every 20 or 16.7 ms.
const u16 kTimerReloads[2][2] = {{0xfae1, 0xeb84}, {0xfbb6, 0xeed8}};
const u8 kRateNumerators[2] = {0x8b, 0x75};
// SOUNDCNT_H high byte by the FIFOs in use (0x08064ea8).
const u8 kFifoEnables[4] = {0x00, 0x03, 0x30, 0x33};
// Bits needed for a ring of n + 1 slots (0x080668c8).
const u8 kRingBits[20] = {0, 1, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5};
// Volume scale by a player's mix divisor (0x080665f8): 256 / n.
const u8 kDivisorScale[20] = {0, 0, 128, 85, 64, 51, 42, 36, 32, 28, 25, 23, 21, 19, 18, 17, 16, 15, 14, 13};
// The arpeggio step of each tick (0x08065cb8) and the vibrato sine (0x08065cd8).
const u8 kArpeggio[32] = {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
                          1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1};
const u8 kSine[32] = {0, 24, 49, 74, 97, 120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253,
                      255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97, 74, 49, 24};
// Amiga periods, 72 notes for each of the 16 finetunes (0x08065cf8).
const u16* Periods() { return reinterpret_cast<const u16*>(0x08065cf8); }
u16 PeriodAt(u32 byteOffset) { return Periods()[byteOffset / 2]; }

const Instrument* RecordAt(const u8* table, u32 index) {
    return reinterpret_cast<const Instrument*>(table + 4 + index * 12);
}

// The instrument's sample data and loop into a channel.
void LoadInstrument(Channel* ch, const Instrument* in) {
    ch->loops = u8(in->loopsAndOffset);
    ch->samples = reinterpret_cast<const s8*>(reinterpret_cast<const u8*>(in) + (s32(in->loopsAndOffset) >> 8));
    ch->loopLength = in->loopLength * 2u;
    ch->loopStart = in->loopStart * 2u;
    ch->length = in->length * 2u;
}

// 0x08064d5c: the pack, and whether its magic is wrong.
const u8* MusicPack(u32 resource, bool* bad) {
    const u8* pack = static_cast<const u8*>(GetResource(resource));
    *bad = kMagic != *reinterpret_cast<const u32*>(pack);
    return pack;
}

SoundDriver* Driver() { return gSoundDriver; }  // 0x08064d9c (also says whether it exists)

bool SetVolume(u8* volume, u32 value) {  // 0x08064dec: at most 64
    if (value > 64) return false;
    *volume = u8(value);
    return true;
}
u8 GetVolume(const u8* volume) { return *volume; }  // 0x08064dfa

void InitHandlePool(SoundDriver* d) {  // 0x08064d4a: ids 15..1 free (id 0 is never handed out)
    HandlePool* p = d->handles;
    p->count = 16;
    for (u32 i = 15; i != 0; --i) p->free[i] = u8(i);
}

Player* CreatePlayer(u32 channels) {  // 0x08065430
    u32 channelBytes = channels * 64 + 16;
    u32 ring = 1u << kRingBits[channels];
    u32 mask = ring - 1;
    u32 size = channelBytes + ring + 3;
    Player* p = static_cast<Player*>(HeapAlloc(size));
    MemFill(p, 0, size);  // 0x080633c2
    p->channelCount = u8(channels);
    p->mixDivisor = u8(channels);
    FreeSlots* f = reinterpret_cast<FreeSlots*>(reinterpret_cast<u8*>(p) + channelBytes);
    p->free = f;
    f->mask = u8(mask);
    u32 tail = channels & mask;
    f->tail = u8(tail);
    u32 i = 0;
    do {
        f->slots[i] = u8(i);
        i = (i + 1) & mask;
    } while (i != tail);
    p->volume = 64;
    for (u32 c = 0; c < channels; ++c) {
        MemFill(&p->channels[c], 0, 64);
        p->channels[c].flags |= kOn;
        p->channels[c].slot = u8(c);
    }
    p->flags = 1;
    return p;
}

void DestroyPlayer(Player* p) { HeapFree(p); }  // 0x0806553e

// A free channel of the effect player and a handle for it. When the handles
// run out the channel taken from the ring is lost.
Channel* AllocChannel(SoundDriver* d, Player* p, SoundHandle* handle) {  // 0x08064f28
    FreeSlots* f = p->free;
    if (f->head == f->tail) return nullptr;
    u32 slot = f->slots[f->head];
    f->head = u8((f->head + 1) & f->mask);
    HandlePool* h = d->handles;
    u32 n = h->count - 1;
    if (n == 0) return nullptr;
    h->count = u8(n);
    u32 id = h->free[n];
    u32 serial = ++h->serial;
    u32 value = serial | id << 24;
    h->entries[id].used = 1;
    h->entries[id].slot = u8(slot);
    h->entries[id].handle = value;
    *handle = reinterpret_cast<SoundHandle>(value);
    return &p->channels[slot];
}

// 0x08064f7a (unused): the handle half of AllocChannel on its own.

// A finished channel back to the ring, its handle back to the pool.
void ReleaseChannel(SoundDriver* d, Player* p, Channel* ch) {  // 0x08064fd6
    FreeSlots* f = p->free;
    u32 tail = f->tail;
    f->tail = u8((tail + 1) & f->mask);
    f->slots[tail] = ch->slot;
    u32 value = reinterpret_cast<u32>(ch->handle);
    ch->handle = nullptr;
    u32 id = value >> 24;
    HandlePool* h = d->handles;
    u32 n = ++h->count;
    h->free[n - 1] = u8(id);
    h->entries[id].handle = 0;
}

// The channel of a live handle (0x08064f9e).
Channel* FindChannel(SoundHandle handle) {
    SoundDriver* d = Driver();
    if (!handle || !d) return nullptr;
    u32 value = reinterpret_cast<u32>(handle);
    const HandlePool::Entry& e = d->handles->entries[value >> 24];
    if (value != e.handle) return nullptr;
    return &d->effectPlayer->channels[e.slot];
}

void ForEachChannel(Player* p, void (*fn)(Channel*)) {  // 0x08065294
    for (u32 i = 0; i < p->channelCount; ++i) fn(&p->channels[i]);
}
void PauseChannel(Channel* ch) { ch->flags &= ~kOn; }                // 0x080652ac
void ResumeChannel(Channel* ch) { ch->flags |= kOn; }                // 0x080652b8
void StopChannelSound(Channel* ch) { DriverStopSound(ch->handle); }  // 0x080652c4
void EndChannelLoop(Channel* ch);                                    // 0x080652ce
}  // namespace

bool EndSoundLoop(SoundHandle handle);  // 0x080650c2

namespace {
void EndChannelLoop(Channel* ch) { EndSoundLoop(ch->handle); }
}  // namespace

// ---------------------------------------------------------------------------
// Set-up

// `rate` (0 or 1) is whatever r1 held at the call: 0x08060a58 does not set it.
bool InitSoundDriver(u32 resource, u32 rate) {  // 0x08064c00
    bool bad;
    const u8* pack = MusicPack(resource, &bad);
    if (bad || Driver()) return false;
    SoundDriver* d = static_cast<SoundDriver*>(HeapAlloc(sizeof(SoundDriver)));
    MemFill(d, 0, sizeof(SoundDriver));
    MemFill(gMixBuffer, 0, sizeof gMixBuffer);
    d->music = &d->musicState;
    d->handles = &d->handlePool;
    d->mix = &d->mixState;
    d->mix->buffer = gMixBuffer;
    d->mix->half = 0x100;
    InitHandlePool(d);
    d->instruments = pack + reinterpret_cast<const u32*>(pack)[2];
    d->effects = pack + reinterpret_cast<const u32*>(pack)[3];
    d->songs = pack + reinterpret_cast<const u32*>(pack)[1];
    d->magic = kMagic;
    d->timer2 = kTimerReloads[rate][1];
    d->timer0 = kTimerReloads[rate][0];
    d->rate = kRateNumerators[rate];
    gSoundDriver = d;
    CreateEffectPlayer(8, 4);
    SetVolume(&d->masterVolume, 64);
    SoundDriverStart();
    return true;
}

bool SoundDriverReady() { return Driver() != nullptr; }  // 0x08064d38 (unused)

u32 SongCount(u32 resource) {  // 0x08064d6c (unused)
    bool bad;
    const u8* pack = MusicPack(resource, &bad);
    if (bad) return 0;
    return *reinterpret_cast<const u32*>(pack + reinterpret_cast<const u32*>(pack)[1]);
}

u32 SoundEffectCount(u32 resource) {  // 0x08064d84 (unused)
    bool bad;
    const u8* pack = MusicPack(resource, &bad);
    if (bad) return 0;
    return *reinterpret_cast<const u32*>(pack + reinterpret_cast<const u32*>(pack)[3]);
}

// A new effect player (the old one is freed): `channels` channels mixed as
// if `divisor` played at once. The boot uses 12 and 6.
void CreateEffectPlayer(u32 channels, u8 divisor) {  // 0x08064db4
    SoundDriver* d = Driver();
    if (!d) return;
    if (Player* old = d->effectPlayer) {
        d->effectPlayer = nullptr;
        DestroyPlayer(old);
    }
    Player* p = CreatePlayer(channels);
    d->effectPlayer = p;
    p->mixDivisor = divisor;
    p->flags |= 1;
}

bool SetDriverVolume(u8 volume) {  // 0x08064dfe (unused)
    SoundDriver* d = Driver();
    return d && SetVolume(&d->masterVolume, volume);
}
u8 DriverVolume() {  // 0x08064e24 (unused)
    SoundDriver* d = Driver();
    return d ? GetVolume(&d->masterVolume) : 0;
}

void SoundDriverStart() {  // 0x080652d8
    SoundDriver* d = Driver();
    if (!d) return;
    REG_DMA1CNT_H = 0;
    REG_DMA2CNT_H = 0;
    REG_TM0CNT_H = 0;
    REG_TM2CNT_H = 0;
    REG_TM2CNT_L = d->timer2;
    REG_TM0CNT_L = d->timer0;
    REG_TM2CNT_H = 0xc1;       // on, interrupt, 1/64 clock
    REG_SOUNDCNT_H = 0x880e;   // FIFO A on timer 0 and reset, B too; full volume
    REG_SOUNDCNT_X = 0x8f;
    REG_DMA1DAD = gba::IO + 0x0a0;  // FIFO A
    REG_DMA1SAD = reinterpret_cast<u32>(d->mix->buffer);
    REG_DMA2SAD = reinterpret_cast<u32>(d->mix->buffer + 0x200);
    REG_DMA2DAD = gba::IO + 0x0a4;  // FIFO B
    d->flags |= 1;
}

void SoundDriverStop() {  // 0x0806534e
    SoundDriver* d = Driver();
    if (!d) return;
    d->flags &= ~5;
    REG_DMA1CNT_H = 0;
    REG_DMA2CNT_H = 0;
    reinterpret_cast<vu8*>(&REG_SOUNDCNT_H)[1] &= ~0x33;
}

// The timer 2 interrupt: once a buffer has been mixed, restart the FIFO DMA
// at the start of the double buffer (every other frame) and enable the
// FIFOs that have voices.
void SoundDriverTimer() {  // 0x08064e40
    SoundDriver* d = Driver();
    if (!d || !(d->flags & 4)) return;
    if (!(d->frame & 1)) {
        REG_DMA1CNT = 0x86400004;
        REG_DMA2CNT = 0x86400004;
        REG_DMA1CNT_H = 0x0440;
        REG_DMA2CNT_H = 0x0440;
        REG_DMA1CNT_H = 0xb600;  // on, repeat, 32-bit, FIFO timing
        REG_DMA2CNT_H = 0xb600;
        REG_TM0CNT_H = 0x80;
    }
    reinterpret_cast<vu8*>(&REG_SOUNDCNT_H)[1] = kFifoEnables[d->fifos];
    d->flags &= ~4;
}

// ---------------------------------------------------------------------------
// Sound effects

SoundHandle DriverPlaySound(s32 sound, u8 volume, u8 arg) {  // 0x08064eac
    SoundDriver* d = Driver();
    if (!d) return nullptr;
    if (u32(sound) >= d->effects[0]) return nullptr;
    SoundHandle handle;
    Channel* ch = AllocChannel(d, d->effectPlayer, &handle);
    if (!ch) return nullptr;
    ch->portaSpeed = u8(sound);
    const Instrument* in = RecordAt(d->effects, u32(sound));
    ch->volume = volume;
    ch->priority = arg;
    LoadInstrument(ch, in);
    ch->position = 0;
    ch->period = 0x1e0;
    ch->handle = handle;
    ch->flags = kOn | kPlaying;
    return handle;
}

bool IsSoundPlaying(SoundHandle handle) { return FindChannel(handle) != nullptr; }  // 0x08064f9e

bool DriverStopSound(SoundHandle handle) {  // 0x0806500a
    Channel* ch = FindChannel(handle);
    if (!ch) return false;
    ch->flags &= ~kPlaying;
    return true;
}

void SetSoundVolume(SoundHandle handle, u8 volume) {  // 0x08065026
    if (Channel* ch = FindChannel(handle)) SetVolume(&ch->volume, volume);
}

// 0x08065040 (unused): pushes one register and pops two, so it returns
// with the stack off by four.
u8 SoundVolume(SoundHandle handle) {
    Channel* ch = FindChannel(handle);
    return ch ? GetVolume(&ch->volume) : 0;
}

// 0x08065058 (unused): meant to add to the volume, but it clamps the wrong
// register and hands SetVolume address 0 or 64 instead of the channel's.
bool AddSoundVolume(SoundHandle handle, s32 delta) {
    Channel* ch = FindChannel(handle);
    if (!ch) return false;
    (void)delta;
    return true;
}

bool RestartSound(SoundHandle handle) {  // 0x08065080 (unused)
    Channel* ch = FindChannel(handle);
    if (!ch) return false;
    ch->position = 0;
    return true;
}

bool SetSoundPitch(SoundHandle handle, u16 period) {  // 0x08065096
    Channel* ch = FindChannel(handle);
    if (!ch) return false;
    ch->period = period;
    return true;
}

bool SetSoundPriority(SoundHandle handle, u16 priority) {  // 0x080650ac (unused)
    Channel* ch = FindChannel(handle);
    if (!ch) return false;
    ch->priority = priority;
    return true;
}

// A looping sound plays to its end and stops (the loop length's low half
// is cleared).
bool EndSoundLoop(SoundHandle handle) {  // 0x080650c2
    Channel* ch = FindChannel(handle);
    if (!ch) return false;
    ch->loopLength &= 0xffff0000u;  // a halfword store
    return true;
}

// 0x080650d8 (unused): the loops left, -1 for forever. It calls without
// saving its return address, so it returns into itself.
s32 SoundLoopsLeft(SoundHandle handle) {
    Channel* ch = FindChannel(handle);
    if (!ch) return 0;
    return ch->loops ? ch->loops : -1;
}

void PauseSound() { ForEachChannel(Driver()->effectPlayer, &PauseChannel); }    // 0x08065204
void ResumeSound() { ForEachChannel(Driver()->effectPlayer, &ResumeChannel); }  // 0x08065228
void DriverStopAllSounds() { ForEachChannel(Driver()->effectPlayer, &StopChannelSound); }  // 0x0806524c
void EndAllSoundLoops() { ForEachChannel(Driver()->effectPlayer, &EndChannelLoop); }       // 0x08065270 (unused)

bool PauseEffects() {  // 0x080651c6 (unused)
    SoundDriver* d = Driver();
    if (!d) return false;
    d->effectPlayer->flags &= ~1;
    return true;
}
bool ResumeEffects() {  // 0x080651e4 (unused)
    SoundDriver* d = Driver();
    if (!d) return false;
    d->effectPlayer->flags |= 1;
    return true;
}

bool SetMasterVolume(u8 volume) {  // 0x08065188: the effect player's volume
    SoundDriver* d = Driver();
    return d && SetVolume(&d->effectPlayer->volume, volume);
}
u8 MasterVolume() {  // 0x080651aa
    SoundDriver* d = Driver();
    return d ? GetVolume(&d->effectPlayer->volume) : 0;
}

// ---------------------------------------------------------------------------
// Music

void PauseMusic() {  // 0x080650ea (unused)
    SoundDriver* d = Driver();
    if (!d) return;
    Music* m = d->music;
    if ((m->flags & kLoaded) && (m->flags & kMusicPlaying)) m->flags &= ~kMusicPlaying;
}
void ResumeMusic() {  // 0x08065112 (unused)
    SoundDriver* d = Driver();
    if (!d) return;
    Music* m = d->music;
    if ((m->flags & kLoaded) && !(m->flags & kMusicPlaying)) m->flags |= kMusicPlaying;
}

void SetMusicVolume(u8 volume) {  // 0x0806513a
    SoundDriver* d = Driver();
    if (d && (d->music->flags & kMusicPlaying)) SetVolume(&d->music->player->volume, volume);
}
u8 DriverMusicVolume() {  // 0x08065164
    SoundDriver* d = Driver();
    if (!d || !(d->music->flags & kMusicPlaying)) return 0;
    return GetVolume(&d->music->player->volume);
}

void StartSong(u32 song) {  // 0x08065380
    SoundDriver* d = Driver();
    if (!d) return;
    Music* m = d->music;
    if (m->flags & kLoaded) CancelMusicFadeNow();
    const u8* s = d->songs + reinterpret_cast<const u32*>(d->songs + 4)[song];
    MemFill(m, 0, sizeof(Music));
    m->song = s;
    d->frame = 0;
    m->order = 0;
    m->row = 0;
    m->orderCount = s[4];
    m->rowOffset = reinterpret_cast<const u16*>(s + 8)[m->order];
    m->tick = 6;
    m->speed = 6;
    m->player = CreatePlayer(s[6]);
    m->flags |= kMusicPlaying | kLoaded;
}

// Stops and frees the song (the "fade" names are the game's use of it).
void CancelMusicFadeNow() {  // 0x080653ec
    SoundDriver* d = Driver();
    if (!d) return;
    Music* m = d->music;
    if (!(m->flags & kLoaded)) return;
    m->flags &= ~(kMusicPlaying | kLoaded);
    Player* p = m->player;
    m->player = nullptr;
    DestroyPlayer(p);
}

bool MusicFadeRunning() {  // 0x08065416: a song is loaded
    SoundDriver* d = Driver();
    return d && (d->music->flags & kLoaded);
}

namespace {

// ---- row effects (0x08065990, by the cell's effect)
void RowTonePorta(Music*, Channel* ch, u8 p) { if (p) ch->portaSpeed = p; }  // 0x080659d0
void RowVibrato(Music*, Channel* ch, u8 p) {  // 0x080659d8
    if (p >> 4) ch->vibratoSpeed = p >> 4;
    if (p & 15) ch->vibratoDepth = p & 15;
}
void RowTremolo(Music*, Channel* ch, u8 p) {  // 0x080659e8
    if (p >> 4) ch->tremoloSpeed = p >> 4;
    if (p & 15) ch->tremoloDepth = p & 15;
}
// The offset only takes effect through E9x.
void RowSampleOffset(Music*, Channel* ch, u8 p) { if (p) ch->retrigger = u16(p << 8); }  // 0x080659f8
void RowJump(Music* m, Channel*, u8 p) {  // 0x08065a02
    if (m->flags & kJump) return;
    m->flags |= kJump;
    m->order = p;
    m->jumpOffset = reinterpret_cast<const u16*>(m->song + 8)[p];
}
void RowVolume(Music*, Channel* ch, u8 p) { ch->volume = p; }  // 0x08065a1c
// The row is taken as is, not as decimal digits.
void RowBreak(Music* m, Channel*, u8 p) {  // 0x08065a20
    if (m->flags & kBreak) return;
    m->flags |= kBreak;
    m->breakRow = p;
}
void RowSpeed(Music* m, Channel*, u8 p) { if (p <= 31) m->speed = p; }  // 0x08065a30

// ---- extended effects (0x08065a50, by the parameter's high nibble)
// E1x and E2x shift the parameter right by 15, so they never change the pitch.
void ExtFinePortaUp(Music*, Channel* ch, u8 p) { ch->period = u16(ch->period - (p >> 15)); }    // 0x08065a90
void ExtFinePortaDown(Music*, Channel* ch, u8 p) { ch->period = u16(ch->period + (p >> 15)); }  // 0x08065a9a
void ExtVibratoWave(Music*, Channel* ch, u8 p) { ch->waveforms = u8((ch->waveforms & 0xf0) | (p & 15)); }  // 0x08065aa4
void ExtFinetune(Music*, Channel*, u8) {}  // 0x08065ab4
// Jumps the row data back, without the row counter.
void ExtPatternLoop(Music* m, Channel*, u8 p) {  // 0x08065ab6
    u32 x = p & 15;
    if (x == 0) {
        m->jumpOffset = m->rowOffset;
        return;
    }
    s32 left = s32(m->loopCount) - 1;
    if (left < 0) {
        m->loopCount = u8(x);
    } else {
        m->loopCount = u8(left);
        if (left == 0) return;
    }
    m->rowOffset = m->jumpOffset;
}
void ExtTremoloWave(Music*, Channel* ch, u8 p) { ch->waveforms = u8((ch->waveforms & 15) | (p & 15) << 4); }  // 0x08065ad8
void ExtFineVolumeUp(Music*, Channel* ch, u8 p) {  // 0x08065ae8
    u32 v = ch->volume + (p & 15);
    ch->volume = u8(v > 64 ? 64 : v);
}
void ExtFineVolumeDown(Music*, Channel* ch, u8 p) {  // 0x08065afa
    s32 v = s32(ch->volume) - (p & 15);
    ch->volume = u8(v < 0 ? 0 : v);
}
void ExtPatternDelay(Music* m, Channel*, u8 p) { m->patternDelay = p & 15; }  // 0x08065b0a

using Effect = void (*)(Music*, Channel*, u8);
const Effect kExtended[16] = {
    nullptr, &ExtFinePortaUp, &ExtFinePortaDown, nullptr, &ExtVibratoWave, &ExtFinetune,
    &ExtPatternLoop, &ExtTremoloWave, nullptr, nullptr, &ExtFineVolumeUp, &ExtFineVolumeDown,
    nullptr, nullptr, &ExtPatternDelay, nullptr};
void RowExtended(Music* m, Channel* ch, u8 p) {  // 0x08065a38
    if (Effect e = kExtended[p >> 4]) e(m, ch, p);
}
const Effect kRowEffects[16] = {
    nullptr, nullptr, nullptr, &RowTonePorta, &RowVibrato, nullptr, nullptr, &RowTremolo,
    nullptr, &RowSampleOffset, nullptr, &RowJump, &RowVolume, &RowBreak, &RowExtended, &RowSpeed};

// ---- tick effects (0x08065b40, by the cell's effect)
void TickVolumeSlide(Music*, Channel* ch, u8 p) {  // 0x08065c42
    if (p >= 16) {
        u32 v = ch->volume + (p >> 4);
        ch->volume = u8(v > 64 ? 64 : v);
    } else {
        s32 v = s32(ch->volume) - p;
        ch->volume = u8(v < 0 ? 0 : v);
    }
}
void TickArpeggio(Music* m, Channel* ch, u8 p) {  // 0x08065b80
    if (!p) return;
    u32 index = ch->noteIndex;
    switch (kArpeggio[m->tick]) {
    case 0: break;
    case 1: index += (p >> 4) * 2; break;
    default: index += (p & 15) * 2; break;
    }
    ch->period = PeriodAt(index);
}
void TickPortaUp(Music*, Channel* ch, u8 p) { ch->period = u16(ch->period - p); }    // 0x08065bac
void TickPortaDown(Music*, Channel* ch, u8 p) { ch->period = u16(ch->period + p); }  // 0x08065bb4
void TickTonePorta(Music* m, Channel* ch, u8 p) {  // 0x08065bbc (with 5: volume slide too)
    s32 cur = ch->period, target = ch->targetPeriod;
    if (cur < target) {
        cur += ch->portaSpeed;
        ch->period = u16(cur);
        if (target <= cur) ch->period = u16(target);
    } else if (cur > target) {
        cur -= ch->portaSpeed;
        ch->period = u16(cur);
        if (target > cur) ch->period = u16(target);
    }
    if ((ch->effect >> 4) == 5) TickVolumeSlide(m, ch, p);
}
// Around the note's period; waveform 0 sine, 1 ramp, others square.
void TickVibrato(Music* m, Channel* ch, u8 p) {  // 0x08065bec (with 6: volume slide too)
    s32 pos = ch->vibratoPos;
    u32 i = (u32(pos) << 25) >> 27;
    bool negative = pos < 0;
    u32 wave;
    switch (ch->waveforms & 15) {
    case 0: wave = kSine[i]; break;
    case 1: wave = negative ? i * 8 : 255 - i * 8; break;
    default: wave = 255; break;
    }
    u32 delta = (wave * ch->vibratoDepth) >> 7;
    ch->period = u16(negative ? ch->targetPeriod - delta : ch->targetPeriod + delta);
    ch->vibratoPos = s8(ch->vibratoPos + ch->vibratoSpeed * 4);
    if ((ch->effect >> 4) == 6) TickVolumeSlide(m, ch, p);
}
// Only the position moves; the volume is not touched.
void TickTremolo(Music*, Channel* ch, u8) {  // 0x08065c62
    s32 pos = ch->tremoloPos + ch->tremoloSpeed;
    if (pos >= 32) pos -= 64;
    ch->tremoloPos = s8(pos);
}
void TickExtended(Music* m, Channel* ch, u8 p) {  // 0x08065c72: E9x retrigger, ECx cut
    u32 x = p & 15;
    switch (p >> 4) {
    case 9:
        if (x != 0 && m->tick % x != 0) return;
        ch->position = ch->retrigger;
        break;
    case 12:
        if (m->tick == x) ch->flags &= ~kPlaying;
        break;
    }
}
const Effect kTickEffects[16] = {
    &TickArpeggio, &TickPortaUp, &TickPortaDown, &TickTonePorta, &TickVibrato, &TickTonePorta,
    &TickVibrato, &TickTremolo, nullptr, nullptr, &TickVolumeSlide, nullptr,
    nullptr, nullptr, &TickExtended, nullptr};

void TickEffects(Music* m) {  // 0x08065b18
    Player* p = m->player;
    for (u32 i = 0; i < p->channelCount; ++i) {
        Channel* ch = &p->channels[i];
        if (Effect e = kTickEffects[ch->effect >> 4]) e(m, ch, ch->param);
    }
}

// The next row: pending jumps and breaks first, then each channel's cell.
void ReadRow(SoundDriver* d, Music* m) {  // 0x08065870
    const u8* instruments = d->instruments;
    if (m->flags & kJump) {
        m->rowOffset = m->jumpOffset;
        m->row = 0;
    }
    if (m->flags & kBreak) {
        m->row = m->breakRow < 64 ? m->breakRow : 0;
        if (!(m->flags & kJump)) {
            u32 o = m->order + 1u;
            if (o >= m->orderCount) o = 0;
            m->order = u8(o);
            m->rowOffset = reinterpret_cast<const u16*>(m->song + 8)[o];
        }
    }
    m->flags &= ~(kBreak | kJump);
    m->cell = m->song + m->rowOffset;
    Player* p = m->player;
    for (u32 c = 0; c < p->channelCount; ++c) {
        Channel* ch = &p->channels[c];
        const u8* cell = m->cell;
        ch->effect = cell[0];
        u32 effect = cell[0] >> 4;
        if (cell[1]) {
            const Instrument* in = RecordAt(instruments, cell[1] - 1u);
            ch->instrument = in;
            ch->volume = in->volume;
            LoadInstrument(ch, in);
        }
        if (cell[2]) {
            u32 note = (cell[2] - 1u) * 2;
            ch->position = 0;
            ch->note = u8(note);
            ch->noteIndex = u16(note + ch->instrument->finetune * 144);
            ch->targetPeriod = PeriodAt(ch->noteIndex);
            if ((ch->waveforms & 15) <= 3) ch->vibratoPos = 0;
            if ((ch->waveforms >> 4) <= 3) ch->tremoloPos = 0;
            if (effect != 3 && effect != 5) {
                ch->flags = kOn | kPlaying;
                ch->period = ch->targetPeriod;
            }
        }
        u8 param = cell[3];
        ch->param = param;
        if (effect + param != 0) {
            if (Effect e = kRowEffects[effect]) e(m, ch, param);
        }
        m->cell += 4;
    }
    m->rowOffset = u16(m->rowOffset + p->channelCount * 4);
}

// ---- mixing

// 0x03002ce4 (ARM, IWRAM): 256 samples of a looping voice added to `out`.
IWRAM_CODE void MixLooping(s8* out, u32 volume, Channel* ch, u32 step) {
    const s8* s = ch->samples;
    u32 end = (ch->loopLength + ch->loopStart) << 15;
    u32 loop = ch->loopLength << 15;
    u32 pos = ch->position;
    u32 n = 256;
    bool wrapped = pos >= end;
    for (;;) {
        if (!wrapped) {
            s32 v = out[0] + ((s[pos >> 15] * s32(volume)) >> 12);
            *out++ = s8(v < -128 ? -128 : v > 127 ? 127 : v);
            pos += step;
            wrapped = pos > end;
            if (!wrapped) {
                if (--n == 0) break;
                continue;
            }
        }
        // Back to the loop start; a counted loop that runs out stops the voice.
        wrapped = false;
        pos -= loop;
        s32 left = s32(ch->loops) - 1;
        if (left >= 0) ch->loops = u8(left);
        if (left == 0) {
            ch->flags &= ~kPlaying;
            break;
        }
        if (--n == 0) break;
    }
    ch->position = pos;
}

// 0x03002d88 (ARM, IWRAM): a one-shot voice, up to its end.
IWRAM_CODE void MixOnce(s8* out, u32 volume, Channel* ch, u32 step) {
    const s8* s = ch->samples;
    u32 end = ch->length << 15;
    u32 pos = ch->position;
    u32 stop = pos + (step << 8);
    if (stop < end) {
        end = stop;
    } else {
        ch->flags &= ~kPlaying;
    }
    while (pos < end) {
        s32 v = out[0] + ((s[pos >> 15] * s32(volume)) >> 12);
        *out++ = s8(v < -128 ? -128 : v > 127 ? 127 : v);
        pos += step;
    }
    ch->position = pos;
}

// Each playing channel becomes a voice, inserted by priority; finished
// effect channels give back their handle. Returns the players' divisors.
u32 AddVoices(SoundDriver* d, Player* p, u32 master, MixState* mix, u32* used) {  // 0x0806564e
    u32 n = p->channelCount;
    if (n == 0) return 0;
    u32 scale = 256;
    u32 divisors = 0;
    if (n != 1) {
        u32 div = p->mixDivisor;
        divisors = div;
        scale = div <= 1 ? 0 : kDivisorScale[div];  // 0 or 1: silent
    }
    u32 gain = (p->volume * scale * master) >> 6;
    u8* list = reinterpret_cast<u8*>(mix->list);
    for (s32 i = s32(n) - 1; i >= 0; --i) {
        Channel* ch = &p->channels[i];
        if (!(ch->flags & kPlaying)) {
            if (ch->handle) ReleaseChannel(d, p, ch);
            continue;
        }
        if (!(ch->flags & kOn)) continue;
        u32 volume = (gain * ch->volume) >> 5;
        u32 key = ch->priority;
        u32 at = 0;
        u32 node;
        for (;;) {
            node = *reinterpret_cast<u32*>(list + at);
            if (key <= (node & 0xffff)) break;
            at = node >> 16;
        }
        *used += 4;
        *reinterpret_cast<u16*>(list + at) = u16(key);
        *reinterpret_cast<u16*>(list + at + 2) = u16(*used);
        *reinterpret_cast<u32*>(list + *used) = node;
        MixState::Voice* v = &mix->voices[*used / 4];
        v->volume = u16(volume);
        v->flags = u8((ch->loopLength > 2 ? 1 : 0) | (i & 1) << 1);
        v->channel = ch;
        u32 step = u32(d->rate) << 16;
        if (ch->period) step /= ch->period;
        v->step = step;
    }
    return divisors;
}

// Clears this frame's halves of both buffers and lists the voices.
u32 PrepareVoices(SoundDriver* d) {  // 0x08065594
    MixState* mix = d->mix;
    s8* half = mix->buffer + ((d->frame & 1) << 8);
    MemFill(half, 0, 256);
    MemFill(half + 0x200, 0, 256);
    mix->list[0] = 0xffffffff;
    u32 used = 0, divisors = 0;
    if (Player* fx = d->effectPlayer) {
        if (fx->flags & 1) divisors += AddVoices(d, fx, d->masterVolume, mix, &used);
    }
    Music* m = d->music;
    if (m->flags & kMusicPlaying) {
        Player* p = m->player;
        if (p->flags & 1) divisors += AddVoices(d, p, d->masterVolume, mix, &used);
    }
    return divisors;
}

// Every voice into its FIFO's buffer, in list order. The ROM picks the
// routine from a table of eight (0x08065548) by loop, first voice of its
// buffer and a volume budget, but every entry is one of the two mixers.
void MixVoices(SoundDriver* d, u32 budget) {  // 0x08065708
    MixState* mix = d->mix;
    s8* base = mix->buffer + ((d->frame & 1) << 8);
    u32 fifos = 0;
    const u8* list = reinterpret_cast<const u8*>(mix->list);
    for (u32 at = *reinterpret_cast<const u16*>(list + 2); at != 0xffff;
         at = *reinterpret_cast<const u16*>(list + at + 2)) {
        MixState::Voice* v = &mix->voices[at / 4];
        s8* out = base;
        u32 bit = 1;
        if (v->flags & 2) {
            out += mix->half * 2;
            bit = 2;
        }
        fifos |= bit;
        if (v->volume && budget) --budget;
        if (v->flags & 1) MixLooping(out, v->volume, v->channel, v->step);
        else MixOnce(out, v->volume, v->channel, v->step);
    }
    d->fifos = u8(fifos);
}

void MixFrame(SoundDriver* d) {  // 0x08065568
    u32 divisors = PrepareVoices(d);
    MixVoices(d, divisors);
}
}  // namespace

// 0x0806579c, 0x080657cc and 0x08065830 (unused, the last two ARM): the
// position updates of a silent voice. The ARM one-shot one compares with a
// register it never loads.
void SkipSilentVoice(void* channel, u32 step) {  // 0x0806579c
    Channel* ch = static_cast<Channel*>(channel);
    u32 limit = ch->length << 15;
    u32 pos = (ch->position << 15) + (step << 8);
    if (pos >= limit) {
        s32 left = s32(ch->loops) - 1;
        if (left == 0) {
            ch->flags &= ~kPlaying;
            return;
        }
        if (left > 0) ch->loops = u8(left);
        do pos -= limit; while (pos >= limit);
    }
    ch->position = pos >> 15;
}

// Once a frame (the sound timer handler): the song's tick or row, then the
// next 256 samples.
void SoundDriverUpdate() {  // 0x080654b8
    SoundDriver* d = Driver();
    if (!d || (d->flags & 4) || !(d->flags & 1)) return;
    Music* m = d->music;
    ++d->frame;
    if (m->flags & kMusicPlaying) {
        if (u8(++m->tick) < m->speed) {
            TickEffects(m);
        } else if (s32(m->patternDelay) - 1 >= 0) {
            --m->patternDelay;
        } else {
            m->tick = 0;
            ReadRow(d, m);
            if (++m->row >= 64) {
                m->row = 0;
                u32 o = m->order + 1u;
                if (o >= m->orderCount) o = 0;
                m->order = u8(o);
                m->rowOffset = reinterpret_cast<const u16*>(m->song + 8)[o];
            }
        }
    }
    MixFrame(d);
    d->flags |= 4;
}

}  // namespace game
