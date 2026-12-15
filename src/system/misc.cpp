// Small system helpers from the 0x08050000 block.
#include "gba/hardware.hpp"
#include "system/heap.hpp"
#include "system/misc.hpp"

namespace sys {

// 0x0805001c (4 callers): wait for the start of a new frame by watching the
// low byte of VCOUNT leave 0 and come back to 0.
void WaitFrameStart() {
    while (static_cast<u8>(REG_VCOUNT) == 0) {}
    while (static_cast<u8>(REG_VCOUNT) != 0) {}
}

// The debug console's cursor (IWRAM 0x03000124 / 0x03000125): a text row
// (0-19) and column (0-59) of the 4x8-pixel character grid.
u8 g_consoleRow;
u8 g_consoleColumn;

// 0x08050074 (13 callers): move the debug console's cursor.
void SetConsoleCursor(u8 row, u8 column) {
    g_consoleColumn = column;
    g_consoleRow = row;
}

// IWRAM 0x03000130: the debug console saves VRAM to the heap while it is
// open.
bool g_saveVramForConsole;

// 0x080500e8: called once at start-up.
void EnableConsoleVramBackup() { g_saveVramForConsole = true; }  // via 0x080500f4
// 0x08050100, never called.
void DisableConsoleVramBackup() { g_saveVramForConsole = false; }

// 0x08050bd8 (23 callers): copy using the widest access all three of
// dst, src and size allow (32, 16 or 8 bits). The ROM unrolls each loop 4x.
void Copy(void* dst, const void* src, u32 size) {
    const u32 align = reinterpret_cast<uintptr_t>(dst) | reinterpret_cast<uintptr_t>(src) | size;
    if ((align & 3) == 0) {
        auto* d = static_cast<u32*>(dst);
        auto* s = static_cast<const u32*>(src);
        for (u32 n = size >> 2; n; --n) *d++ = *s++;
    } else if ((align & 1) == 0) {
        auto* d = static_cast<u16*>(dst);
        auto* s = static_cast<const u16*>(src);
        for (u32 n = size >> 1; n; --n) *d++ = *s++;
    } else {
        auto* d = static_cast<u8*>(dst);
        auto* s = static_cast<const u8*>(src);
        for (u32 n = size; n; --n) *d++ = *s++;
    }
}

// 240x160 bytes: one mode-4 (8bpp bitmap) frame.
constexpr u32 kVramBackupSize = 0x9600;
// IWRAM 0x0300012c
void* g_vramBackup;

// 0x08050080: save the first 0x9600 bytes of VRAM to the heap, if there is room.
void SaveVram() {
    g_vramBackup = nullptr;
    if (static_cast<u32>(heap::Stat(heap::Query::LargestFree)) >= kVramBackupSize)
        g_vramBackup = heap::Alloc(kVramBackupSize);
    if (g_vramBackup)
        Copy(g_vramBackup, reinterpret_cast<const void*>(gba::VRAM), kVramBackupSize);
}

// 0x080500bc: restore and release the backup taken by SaveVram().
void RestoreVram() {
    if (g_vramBackup) {
        Copy(reinterpret_cast<void*>(gba::VRAM), g_vramBackup, kVramBackupSize);
        heap::Free(g_vramBackup);
        g_vramBackup = nullptr;
    }
}

}  // namespace sys
