#pragma once
#include "gba/hardware.hpp"

namespace input {
extern u16 g_held;     // IWRAM 0x03000126
extern u16 g_pressed;  // IWRAM 0x03000128
void Update();         // 0x08050038
void Reset();          // 0x0805005c
inline bool Held(gba::Key k) { return g_held & k; }
inline bool Pressed(gba::Key k) { return g_pressed & k; }
}  // namespace input
