// Joypad polling.
// Reconstructed from ROM 0x08050038 / 0x0805005c (Thumb).
#include "gba/hardware.hpp"
#include "system/input.hpp"

namespace input {

// IWRAM 0x03000126 / 0x03000128
u16 g_held;     // buttons currently down
u16 g_pressed;  // buttons that went down this frame

// 0x08050038 (6 callers)
void Update() {
    const u16 now = REG_KEYINPUT ^ gba::KEY_MASK;  // hardware is active-low
    g_pressed = now & ~g_held;
    g_held = now;
}

// 0x0805005c (2 callers)
void Reset() {
    g_held = 0;
    g_pressed = 0;
    Update();
}

}  // namespace input
