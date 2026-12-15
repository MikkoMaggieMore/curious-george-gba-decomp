#pragma once
#include "gba/hardware.hpp"

namespace rt {
void HardwareInit();               // 0x08050fd0
void CopyInitSections();           // 0x0804f870
void DoGlobalCtors();              // 0x0804f898
void DoGlobalDtors();              // 0x0804f92c
void CallAtExit();                 // 0x0804f88c
void TrackAlloc(void* p, u32 tag); // 0x08052700
void UntrackAlloc(void* p);        // 0x0805274c
struct AllocRecord { void* ptr; u32 tag; };
extern AllocRecord g_allocs[512];  // 0x03000200
extern s32 g_allocCount;           // 0x03001200
extern u32 g_newCount;             // 0x030001f8
}  // namespace rt
