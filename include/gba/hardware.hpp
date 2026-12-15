// GBA hardware definitions used by the reconstructed sources.
// Independent of the game: these are the console's documented addresses.
#pragma once
#include <cstdint>

using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8  = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using u64 = std::uint64_t;
using s64 = std::int64_t;
using vu8  = volatile u8;
using vu16 = volatile u16;
using vu32 = volatile u32;

namespace gba {

// Code and data the original keeps in IWRAM (fast, 32-bit, no wait
// states). The ROM build copies .iwram from ROM at start-up and leaves
// .iwram_bss cleared (tools/rom/rom.ld); IWRAM code is ARM, called with a
// long call since it is too far from ROM for a BL.
#if defined(__arm__)
#define IWRAM_CODE __attribute__((section(".iwram.text"), target("arm"), long_call, noinline))
#define IWRAM_BSS __attribute__((section(".iwram_bss")))
// For a file compiled as ARM (see ARM_SOURCES in the Makefile): IWRAM_ARM on
// the definition puts the function in IWRAM, IWRAM_CALL on its declaration
// makes callers reach it with a long call.
#define IWRAM_ARM __attribute__((section(".iwram.text"), noinline))
#define IWRAM_CALL __attribute__((long_call))
#else
#define IWRAM_ARM
#define IWRAM_CALL
#define IWRAM_CODE
#define IWRAM_BSS
#endif

// Memory map
constexpr u32 EWRAM  = 0x02000000;  // 256 KiB, 16-bit bus
constexpr u32 IWRAM  = 0x03000000;  // 32 KiB, 32-bit bus
constexpr u32 IO     = 0x04000000;
constexpr u32 PALRAM = 0x05000000;
constexpr u32 VRAM   = 0x06000000;
constexpr u32 OAM    = 0x07000000;
constexpr u32 ROM    = 0x08000000;
constexpr u32 SRAM   = 0x0E000000;

#define REG_DISPCNT (*reinterpret_cast<vu16*>(::gba::IO + 0x000))
#define REG_DISPSTAT (*reinterpret_cast<vu16*>(::gba::IO + 0x004))
#define REG_VCOUNT (*reinterpret_cast<vu16*>(::gba::IO + 0x006))
#define REG_BG0CNT (*reinterpret_cast<vu16*>(::gba::IO + 0x008))
#define REG_BG0HOFS (*reinterpret_cast<vu16*>(::gba::IO + 0x010))
#define REG_BG2HOFS (*reinterpret_cast<vu16*>(::gba::IO + 0x018))
#define REG_BG2VOFS (*reinterpret_cast<vu16*>(::gba::IO + 0x01A))
#define REG_BG2PA (*reinterpret_cast<vu16*>(::gba::IO + 0x020))
#define REG_BG2PB (*reinterpret_cast<vu16*>(::gba::IO + 0x022))
#define REG_BG2PC (*reinterpret_cast<vu16*>(::gba::IO + 0x024))
#define REG_BG2PD (*reinterpret_cast<vu16*>(::gba::IO + 0x026))
#define REG_BG2X (*reinterpret_cast<vu32*>(::gba::IO + 0x028))
#define REG_BG2Y (*reinterpret_cast<vu32*>(::gba::IO + 0x02C))
#define REG_BLDY (*reinterpret_cast<vu16*>(::gba::IO + 0x054))
#define REG_BLDCNT (*reinterpret_cast<vu16*>(::gba::IO + 0x050))
#define REG_BLDALPHA (*reinterpret_cast<vu16*>(::gba::IO + 0x052))
#define REG_SOUNDCNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x082))
#define REG_KEYINPUT (*reinterpret_cast<vu16*>(::gba::IO + 0x130))
#define REG_SOUNDCNT_X (*reinterpret_cast<vu16*>(::gba::IO + 0x084))
#define REG_DMA1SAD (*reinterpret_cast<vu32*>(::gba::IO + 0x0BC))
#define REG_DMA1DAD (*reinterpret_cast<vu32*>(::gba::IO + 0x0C0))
#define REG_DMA1CNT (*reinterpret_cast<vu32*>(::gba::IO + 0x0C4))
#define REG_DMA1CNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x0C6))
#define REG_DMA2SAD (*reinterpret_cast<vu32*>(::gba::IO + 0x0C8))
#define REG_DMA2DAD (*reinterpret_cast<vu32*>(::gba::IO + 0x0CC))
#define REG_DMA2CNT (*reinterpret_cast<vu32*>(::gba::IO + 0x0D0))
#define REG_DMA2CNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x0D2))
#define REG_DMA3SAD (*reinterpret_cast<vu32*>(::gba::IO + 0x0D4))
#define REG_DMA3DAD (*reinterpret_cast<vu32*>(::gba::IO + 0x0D8))
#define REG_DMA3CNT (*reinterpret_cast<vu32*>(::gba::IO + 0x0DC))
#define REG_TM0CNT_L (*reinterpret_cast<vu16*>(::gba::IO + 0x100))
#define REG_TM0CNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x102))
#define REG_TM1CNT_L (*reinterpret_cast<vu16*>(::gba::IO + 0x104))
#define REG_TM1CNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x106))
#define REG_TM2CNT_L (*reinterpret_cast<vu16*>(::gba::IO + 0x108))
#define REG_TM2CNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x10A))
#define REG_SIOMULTI(n) (*reinterpret_cast<vu16*>(::gba::IO + 0x120 + 2 * (n)))
#define REG_SIOCNT (*reinterpret_cast<vu16*>(::gba::IO + 0x128))
#define REG_SIOMLT_SEND (*reinterpret_cast<vu16*>(::gba::IO + 0x12A))
#define REG_RCNT (*reinterpret_cast<vu16*>(::gba::IO + 0x134))
#define REG_TM3CNT_H (*reinterpret_cast<vu16*>(::gba::IO + 0x10E))
#define REG_IE (*reinterpret_cast<vu16*>(::gba::IO + 0x200))
#define REG_IF (*reinterpret_cast<vu16*>(::gba::IO + 0x202))
#define REG_WAITCNT (*reinterpret_cast<vu16*>(::gba::IO + 0x204))
#define REG_IME (*reinterpret_cast<vu16*>(::gba::IO + 0x208))
// The BIOS's interrupt flags (0x03007ff8), which IntrWait checks.
#define INTR_CHECK (*reinterpret_cast<vu16*>(0x03007FF8))

// KEYINPUT bits are active-low; the game XORs with this mask.
constexpr u16 KEY_MASK = 0x03FF;
enum Key : u16 {
    KEY_A = 1 << 0, KEY_B = 1 << 1, KEY_SELECT = 1 << 2, KEY_START = 1 << 3,
    KEY_RIGHT = 1 << 4, KEY_LEFT = 1 << 5, KEY_UP = 1 << 6, KEY_DOWN = 1 << 7,
    KEY_R = 1 << 8, KEY_L = 1 << 9,
};

constexpr u32 SCREEN_W = 240;
constexpr u32 SCREEN_H = 160;

}  // namespace gba
