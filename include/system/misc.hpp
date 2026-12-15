#pragma once
#include "gba/hardware.hpp"

namespace sys {
void WaitFrameStart();                             // 0x0805001c
void SetConsoleCursor(u8 row, u8 column);          // 0x08050074 (debug console)
extern u8 g_consoleRow;                            // IWRAM 0x03000124
extern u8 g_consoleColumn;                         // IWRAM 0x03000125
extern bool g_saveVramForConsole;                  // IWRAM 0x03000130
void EnableConsoleVramBackup();                    // 0x080500e8
void Copy(void* dst, const void* src, u32 size);  // 0x08050bd8
void SaveVram();                                   // 0x08050080
void RestoreVram();                                // 0x080500bc
}  // namespace sys
