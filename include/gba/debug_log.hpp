// Debug text for emulators: mGBA's debug output registers. Compiled in only
// with -DGAME_DEBUG_LOG (make rom EXTRA_ARMFLAGS=-DGAME_DEBUG_LOG); on hardware
// and in other emulators the writes do nothing.
#pragma once
#include "gba/hardware.hpp"

namespace gba {
#ifdef GAME_DEBUG_LOG
inline void DebugLog(const char* text) {
    *reinterpret_cast<volatile u16*>(0x04fff780) = 0xc0de;  // enable
    volatile char* out = reinterpret_cast<volatile char*>(0x04fff600);
    u32 i = 0;
    for (; text[i] && i < 0xff; ++i) out[i] = text[i];
    out[i] = 0;
    *reinterpret_cast<volatile u16*>(0x04fff700) = 0x101;  // level "error" (so it shows by default), send
}
#else
inline void DebugLog(const char*) {}
#endif
}  // namespace gba
