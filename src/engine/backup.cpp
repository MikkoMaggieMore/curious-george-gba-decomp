// Nintendo's save backup libraries, 0x080671a8..0x08067a2c: the EEPROM driver
// (its ID string "EEPROM_V124" is at 0x083dc770), the timer they share for
// time-outs, and part of the flash driver.
//
// EEPROM is a serial chip on the cartridge bus at 0x0d000000. Every access is
// a DMA3 transfer of halfwords whose bit 0 is one bit on the wire, so a
// command is first spread out to one halfword per bit, most significant
// first. Blocks are 8 bytes (four halfwords).
//
// None of it runs: the driver's only user is the Eeprom wrapper in
// src/engine/tasks.cpp, which nothing calls. The flash code is linked but
// never called either. It reads the chip ID, switches 64 KB banks, and reads
// or verifies a sector with the loop copied to the stack, because flash
// cannot be read by code that runs from the cartridge.
#include "game/engine.hpp"
#include "gba/hardware.hpp"

namespace game {

// ---------------------------------------------------------------------------
// The two EEPROM sizes (0x083dc77c and 0x083dc788).

struct EepromType {
    u32 size;         // +0 bytes
    u16 blocks;       // +4 8-byte blocks
    u16 waitState;    // +6 WAITCNT bits 8..10 (the cartridge's wait states)
    u8 addressBits;   // +8 6 for 4 Kbit, 14 for 64 Kbit
};

const EepromType kEeprom4K = {0x200, 0x40, 0x300, 6};      // 0x083dc77c
const EepromType kEeprom64K = {0x2000, 0x400, 0x300, 14};  // 0x083dc788

const EepromType* gEepromType;  // 0x03001f7c

constexpr u16 kEepromOutOfRange = 0x80ff;
constexpr u16 kEepromMismatch = 0x8000;
constexpr u16 kEepromTimedOut = 0xc001;

namespace {
volatile u16* const kEepromPort = reinterpret_cast<volatile u16*>(0x0d000000);

// One DMA3 transfer of `count` halfwords with interrupts off and the
// cartridge's wait states set for the chip.
void EepromDma(const volatile void* src, volatile void* dst, u16 count) {  // 0x080671f0
    u16 ime = REG_IME;
    REG_IME = 0;
    REG_WAITCNT = (REG_WAITCNT & 0xf8ff) | gEepromType->waitState;
    REG_DMA3SAD = reinterpret_cast<u32>(const_cast<const void*>(src));
    REG_DMA3DAD = reinterpret_cast<u32>(const_cast<void*>(dst));
    REG_DMA3CNT = 0x80000000u | count;
    while (*reinterpret_cast<volatile u16*>(0x040000de) & 0x8000) {
    }
    REG_IME = ime;
}

// Write one block. With `wait` the full time-out (about 136 scanlines) is
// always waited out; otherwise it returns as soon as the chip says ready.
u16 EepromProgram(u16 block, const u16* in, bool wait) {  // 0x08067334
    if (block >= gEepromType->blocks) return kEepromOutOfRange;

    // "10", the address, 64 data bits and a stop bit, built from the end.
    u16 bits[2 + 14 + 64 + 1 + 1];
    u16* p = &bits[gEepromType->addressBits + 66];
    *p-- = 0;  // the stop bit
    for (u8 i = 0; i < 4; ++i) {
        u16 word = *in++;
        for (u8 b = 0; b < 16; ++b) {
            *p-- = word;
            word >>= 1;
        }
    }
    for (u8 i = 0; i < gEepromType->addressBits; ++i) {
        *p-- = block;
        block >>= 1;
    }
    *p-- = 0;
    *p = 1;
    EepromDma(bits, kEepromPort, gEepromType->addressBits + 67);

    // The chip pulls bit 0 low while it writes.
    u16 result = 0;
    volatile u16 ready = 0;
    volatile u16 last = REG_VCOUNT;
    volatile u32 elapsed = 0;
    if (ready == 0 && (*kEepromPort & 1)) goto became_ready;
    for (;;) {
        do {
            volatile u16 now = REG_VCOUNT;
            if (now != last) {
                if (now > last) {
                    elapsed += now - last;
                } else {
                    elapsed += now + 228 - last;
                }
                if (elapsed > 136) {
                    if (ready == 0 && !(*kEepromPort & 1)) result = kEepromTimedOut;
                    return result;
                }
                last = now;
            }
        } while (ready != 0 || !(*kEepromPort & 1));
    became_ready:
        ++ready;
        if (!wait) return result;
    }
}
}  // namespace

// Pick the chip size: 4 (Kbit) or 64. Anything else uses 4 Kbit and
// returns 1.
u16 EepromInit(u16 size) {  // 0x080671a8
    if (size == 4) {
        gEepromType = &kEeprom4K;
        return 0;
    }
    if (size == 0x40) {
        gEepromType = &kEeprom64K;
        return 0;
    }
    gEepromType = &kEeprom4K;
    return 1;
}

// Read one block into four halfwords, the last one read first.
u16 EepromReadBlock(u16 block, u16* out) {  // 0x08067270
    if (block >= gEepromType->blocks) return kEepromOutOfRange;

    // "11", the address and a stop bit. The ROM never writes the stop bit:
    // that halfword goes out as whatever the stack held.
    u16 bits[68];
    u16* p = &bits[gEepromType->addressBits + 1];
    for (u8 i = 0; i < gEepromType->addressBits; ++i) {
        *p-- = block;
        block >>= 1;
    }
    *p-- = 1;
    *p = 1;
    EepromDma(bits, kEepromPort, gEepromType->addressBits + 3);

    // 68 bits back: four to skip, then the data.
    EepromDma(kEepromPort, bits, 68);
    const u16* in = &bits[4];
    out += 3;
    for (u8 i = 0; i < 4; ++i) {
        u32 word = 0;
        for (u8 b = 0; b < 16; ++b) {
            word = u16(word << 1) | (*in++ & 1);
        }
        *out-- = u16(word);
    }
    return 0;
}

u16 EepromWriteBlock(u16 block, const u16* in) {  // 0x08067320
    return EepromProgram(block, in, true);
}

// Read the block back and compare.
u16 EepromVerifyBlock(u16 block, const u16* in) {  // 0x08067494
    if (block >= gEepromType->blocks) return kEepromOutOfRange;
    u16 got[4];
    EepromReadBlock(block, got);
    for (u8 i = 0; i < 4; ++i) {
        if (in[i] != got[i]) return kEepromMismatch;
    }
    return 0;
}

// Write and verify, up to three times. Unused.
u16 EepromWriteAndVerify(u16 block, const u16* in) {  // 0x080674ec
    u16 result = 0;
    for (u8 i = 0; i < 3; ++i) {
        result = EepromWriteBlock(block, in);
        if (result != 0) continue;
        result = EepromVerifyBlock(block, in);
        if (result == 0) break;
    }
    return result;
}

// ---------------------------------------------------------------------------
// The time-out timer. Only the flash code starts it.

u8 gBackupTimer;                 // 0x03001f08: 0..3
volatile u16 gBackupTicks;       // 0x03001f0a
vu16* gBackupTimerReg;           // 0x03001f0c: REG_TMxCNT_L
u16 gBackupSavedIme;             // 0x03001f10
volatile u8 gBackupTimedOut;     // 0x03001f80
const u16* gFlashTimeouts;       // 0x03001fa0: {ticks, reload, control} per phase

// The timer interrupt.
void BackupTimerInterrupt() {  // 0x080675ec
    if (gBackupTicks != 0 && --gBackupTicks == 0) gBackupTimedOut = 1;
}

// Use timer `timer` (0..3) and hand back the interrupt handler to install.
// Returns 1 for a bad timer.
u16 SetBackupTimerInterrupt(u8 timer, void (**handler)()) {  // 0x08067614
    if (timer > 3) return 1;
    gBackupTimer = timer;
    gBackupTimerReg = &REG_TM0CNT_L + gBackupTimer * 2;
    *handler = BackupTimerInterrupt;
    return 0;
}

// Start the timer with the time-out for `phase`.
void StartBackupTimer(u8 phase) {  // 0x08067650
    const u16* t = gFlashTimeouts + phase * 3;
    gBackupSavedIme = REG_IME;
    REG_IME = 0;
    gBackupTimerReg[1] = 0;
    REG_IE |= 8 << gBackupTimer;
    gBackupTimedOut = 0;
    gBackupTicks = t[0];
    *gBackupTimerReg++ = t[1];
    *gBackupTimerReg-- = t[2];
    REG_IF = 8 << gBackupTimer;
    REG_IME = 1;
}

void StopBackupTimer() {  // 0x080676f8
    REG_IME = 0;
    *gBackupTimerReg++ = 0;
    *gBackupTimerReg-- = 0;
    REG_IE &= ~(8 << gBackupTimer);
    REG_IME = gBackupSavedIme;
}

// ---------------------------------------------------------------------------
// Flash (unused).

struct FlashType {
    u32 size;         // +0 0x20000 for the 128 KB (two-bank) chips
    u16 sectorSize;   // +4
    u16 unknown_6;
    u8 sectorShift;   // +8
};

const FlashType* gFlash;                            // 0x03001f90
u16 (*gProgramFlashSector)(u16 sector, const u8* src);  // 0x03001f8c
u8 (*gReadFlash1)(const volatile u8* address);     // 0x03001f84

namespace {
volatile u8* Flash(u32 offset) {
    return reinterpret_cast<volatile u8*>(0x0e000000 + offset);
}

void FlashCommand(u8 command) {
    *Flash(0x5555) = 0xaa;
    *Flash(0x2aaa) = 0x55;
    *Flash(0x5555) = command;
}

// The code of `f` (a Thumb function), as halfwords to copy.
template <typename F>
const u16* CodeOf(F f) {
    return reinterpret_cast<const u16*>(reinterpret_cast<u32>(f) & ~1u);
}

template <typename F>
F RunFrom(u16* buffer) {
    return reinterpret_cast<F>(reinterpret_cast<u32>(buffer) + 1);
}

void Delay() {
    for (volatile u16 i = 20000; i != 0; --i) {
    }
}

// Copied to RAM: read one byte of flash.
u8 ReadFlash1(const volatile u8* address) { return *address; }  // 0x0806773c

// Copied to the stack: a byte copy and a byte compare that returns the
// first flash address that differs (0 when all match).
void ReadFlashCore(const volatile u8* src, u8* dst, u32 size) {  // 0x08067780
    while (size-- != 0) *dst++ = *src++;
}

u32 VerifyFlashCore(const u8* src, const volatile u8* flash, u32 size) {  // 0x08067840
    while (size-- != 0) {
        if (*flash != *src++) return reinterpret_cast<u32>(flash);
        ++flash;
    }
    return 0;
}

// Switch to 64 KB bank `bank` of a 128 KB chip.
void SwitchFlashBank(u8 bank) {  // 0x0806752c
    FlashCommand(0xb0);
    *Flash(0) = bank;
}

// The address of `offset` in `sector`, switching banks on 128 KB chips.
volatile u8* SectorAddress(u16 sector, u32 offset) {
    if (gFlash->size == 0x20000) {
        SwitchFlashBank(u8(sector >> 4));
        sector &= 15;
    }
    return Flash((sector << gFlash->sectorShift) + offset);
}
}  // namespace

// Copy ReadFlash1 (2 halfwords) to `buffer` and point gReadFlash1 at it.
void SetReadFlash1(u16* buffer) {  // 0x08067740
    gReadFlash1 = RunFrom<u8 (*)(const volatile u8*)>(buffer);
    const u16* code = CodeOf(ReadFlash1);
    for (u16 n = 2; n != 0; --n) *buffer++ = *code++;
}

// The maker and device ID (maker in the high byte).
u16 ReadFlashId() {  // 0x08067550
    u16 code[32];
    SetReadFlash1(code);
    FlashCommand(0x90);
    Delay();
    u16 id = u16(gReadFlash1(Flash(1)) << 8);
    id |= gReadFlash1(Flash(0));
    FlashCommand(0xf0);
    *Flash(0x5555) = 0xf0;
    Delay();
    return id;
}

void ReadFlash(u16 sector, u32 offset, u8* dst, u32 size) {  // 0x080677a4
    u16 code[0x48];
    volatile u8* src = SectorAddress(sector, offset);
    const u16* from = CodeOf(ReadFlashCore);
    for (u16 n = 0x12; n != 0; --n) code[0x12 - n] = *from++;
    RunFrom<void (*)(const volatile u8*, u8*, u32)>(code)(src, dst, size);
}

u32 VerifyFlashSector(u16 sector, const u8* src) {  // 0x08067870
    u16 code[0x80];
    volatile u8* flash = SectorAddress(sector, 0);
    const u16* from = CodeOf(VerifyFlashCore);
    for (u16 n = 0x18; n != 0; --n) code[0x18 - n] = *from++;
    return RunFrom<u32 (*)(const u8*, const volatile u8*, u32)>(code)(src, flash,
                                                                      gFlash->sectorSize);
}

u32 VerifyFlash(u16 sector, const u8* src, u32 size) {  // 0x08067908
    u16 code[0x80];
    volatile u8* flash = SectorAddress(sector, 0);
    const u16* from = CodeOf(VerifyFlashCore);
    for (u16 n = 0x18; n != 0; --n) code[0x18 - n] = *from++;
    return RunFrom<u32 (*)(const u8*, const volatile u8*, u32)>(code)(src, flash, size);
}

// Program and verify a whole sector, or its first `size` bytes, up to three
// times.
u32 ProgramFlashSectorAndVerify(u16 sector, const u8* src) {  // 0x080679a0
    u32 result = 0;
    for (u8 i = 0; i < 3; ++i) {
        result = gProgramFlashSector(sector, src);
        if (result != 0) continue;
        result = VerifyFlashSector(sector, src);
        if (result == 0) break;
    }
    return result;
}

u32 ProgramFlashSectorAndVerifyNBytes(u16 sector, const u8* src, u32 size) {  // 0x080679e4
    u32 result = 0;
    for (u8 i = 0; i < 3; ++i) {
        result = gProgramFlashSector(sector, src);
        if (result != 0) continue;
        result = VerifyFlash(sector, src, size);
        if (result == 0) break;
    }
    return result;
}

}  // namespace game
