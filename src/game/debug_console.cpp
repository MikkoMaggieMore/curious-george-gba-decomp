// The developer debug console (0x0804f97c..0x08050000 and 0x08000c90): a
// mode-4 bitmap screen of 20 rows by 60 columns of 4x8-pixel text, with a
// scrolling menu picker. Opening it saves the display registers (and, when
// enabled, VRAM) and closing it puts them back. Hand-converted from the ROM.
#include <cstdarg>

#include "game/engine.hpp"
#include "gba/hardware.hpp"
#include "system/input.hpp"
#include "system/misc.hpp"

namespace game {

// 0x08061d14: draw text with a 1bpp font into an 8bpp bitmap.
void DrawBitmapText(const void* font, const char* text, u32 x, u32 y, u16 color, void* bitmap);
extern "C" void* memset(void* p, int c, unsigned n);  // 0x0804f7fc (the C library's)

void DebugScreen();

namespace {
constexpr u32 kRows = 20;
constexpr u32 kLastColumn = 59;
constexpr u32 kRowBytes = 8 * gba::SCREEN_W;            // 0x780: one text row
constexpr u32 kScreenBytes = gba::SCREEN_W * gba::SCREEN_H;  // 0x9600
constexpr u32 kMenuLines = 18;                          // options shown at once
constexpr char kMenuCursor = '+';

u8* Screen() { return reinterpret_cast<u8*>(gba::VRAM); }
u8* BackPage() { return reinterpret_cast<u8*>(gba::VRAM + kScreenBytes); }
volatile u16* Palette() { return reinterpret_cast<volatile u16*>(gba::PALRAM); }
volatile u32* BgRegs() { return reinterpret_cast<volatile u32*>(gba::IO + 0x08); }

const void* gConsoleFont;  // 0x03000120 (the font at 0x083db888)

// 0x03000108..0x03000138: what the console overwrites.
struct SavedDisplay {
    u16 dispcnt;
    u32 bg[4];       // BG0CNT..BG3CNT, BG0HOFS..BG1VOFS
    u16 palette[3];
} gSaved;

// 0x0804fe18
void SaveDisplay() {
    gSaved.dispcnt = REG_DISPCNT;
    for (u32 i = 0; i < 4; ++i) gSaved.bg[i] = BgRegs()[i];
    for (u32 i = 0; i < 3; ++i) gSaved.palette[i] = Palette()[i];
}

// 0x0804fe6c
void RestoreDisplay() {
    REG_DISPCNT = gSaved.dispcnt;
    for (u32 i = 0; i < 4; ++i) BgRegs()[i] = gSaved.bg[i];
    for (u32 i = 0; i < 3; ++i) Palette()[i] = gSaved.palette[i];
}

// 0x0804feb8: interrupts off, DMA sound muted, mode 4 with an unscaled
// background 2, white text on black, cleared screen.
void SetUpConsole() {
    REG_IME = 0;
    REG_SOUNDCNT_H = u16(REG_SOUNDCNT_H & 0xff);
    REG_DISPCNT = 0x404;
    REG_BLDY = 0;
    REG_BG2HOFS = 0;
    REG_BG2VOFS = 0;
    REG_BG2PA = 0x100;
    REG_BG2PB = 0;
    REG_BG2PC = 0;
    REG_BG2PD = 0x100;
    REG_BG2X = 0;
    REG_BG2Y = 0;
    Palette()[0] = 0;
    Palette()[1] = 0x7fff;
    Palette()[2] = 0xff;
    memset(Screen(), 0, kScreenBytes);
    gConsoleFont = reinterpret_cast<const void*>(0x083db888);
    sys::g_consoleRow = 0;
    sys::g_consoleColumn = 0;
}

void EnableInterrupts() { REG_IME = 1; }  // 0x0804ff58

// 0x0804ff64
void DrawChar(u32 row, u32 column, char c) {
    const char text[2] = {c, 0};
    DrawBitmapText(gConsoleFont, text, column * 4, row * 8, 1, Screen());
}

// 0x0804ff9c: move the text up by `rows`, clearing the bottom.
void ScrollUp(u32 rows) {
    const u32 kept = (gba::SCREEN_H - rows * 8) * gba::SCREEN_W;
    sys::Copy(Screen(), Screen() + rows * kRowBytes, kept);
    memset(Screen() + kept, 0, rows * kRowBytes);
}

// 0x0804ffd0: move the text down by `rows` (through the second bitmap page),
// clearing the top.
void ScrollDown(u32 rows) {
    sys::Copy(BackPage(), Screen(), kScreenBytes);
    memset(Screen(), 0, rows * kRowBytes);
    sys::Copy(Screen() + rows * kRowBytes, BackPage(), (gba::SCREEN_H - rows * 8) * gba::SCREEN_W);
}

void NextLine(u8 row) {
    if (++sys::g_consoleRow >= kRows) {
        sys::g_consoleRow = row;
        ScrollUp(1);
    }
}

// 0x0804fa40
void PutChar(char c) {
    const u8 row = sys::g_consoleRow;
    if (c == '\n') {
        sys::g_consoleColumn = 0;
        NextLine(row);
        return;
    }
    DrawChar(row, sys::g_consoleColumn, c);
    if (sys::g_consoleColumn < kLastColumn) {
        ++sys::g_consoleColumn;
    } else {
        sys::g_consoleColumn = 0;
        NextLine(row);
    }
}

// 0x0804f9ec
void Print(const char* s) {
    while (*s) PutChar(*s++);
}

// 0x0804fa0c: print what fits before the last column.
void PrintClipped(const char* s) {
    while (*s && sys::g_consoleColumn < kLastColumn) PutChar(*s++);
}

// 0x0804faa4: blank the cell under the cursor (4 bytes wide at column * 8,
// as the ROM does).
void ClearCell() {
    for (u32 line = 0; line < 8; ++line) {
        u8* p = Screen() + (sys::g_consoleRow * 8 + line) * gba::SCREEN_W + sys::g_consoleColumn * 8;
        *reinterpret_cast<u32*>(p) = 0;
    }
}

// 0x0804fb20
void ClearRow() { memset(Screen() + sys::g_consoleRow * kRowBytes, 0, kRowBytes); }

void PutCharFromFormat(char c, void*) { PutChar(c); }  // 0x0804fe08
}  // namespace

// 0x0804f97c
void OpenDebugConsole() {
    SaveDisplay();
    if (sys::g_saveVramForConsole) sys::SaveVram();
    SetUpConsole();
}

// 0x0804f99c: once every key is released.
void CloseDebugConsole() {
    while (input::g_held) {
        sys::WaitFrameStart();
        input::Update();
    }
    EnableInterrupts();
    if (sys::g_saveVramForConsole) sys::RestoreVram();
    RestoreDisplay();
}

// 0x0804fb44
void DebugWaitForKey() {
    input::Reset();
    do {
        sys::WaitFrameStart();
        input::Update();
    } while (!input::g_pressed);
}

// 0x0804fb64
bool DebugKeyPressed(u16 key) {
    sys::WaitFrameStart();
    input::Update();
    return (key & input::g_held) != 0;
}

// 0x0804fdec
void DebugPrintf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    FormatCore(PutCharFromFormat, nullptr, format, args);
    va_end(args);
}

// 0x0804fb88: print the title and up to 18 options, then let Up / Down move
// the '+' cursor (scrolling the list past 18) until A or Start; returns the
// option's index.
s32 DebugMenuChoice(const char* title, void* state, u32 count) {
    const char* const* options = static_cast<const char* const*>(state);
    u32 top = sys::g_consoleRow;  // the title's row
    u32 first = 0;                // the option on the first line
    u32 line = 0;                 // the cursor's line
    u32 shown = 0;
    Print(title);
    Print("\n");
    while (shown < count && shown < kMenuLines) {
        Print("  ");
        PrintClipped(options[shown]);
        Print("\n");
        ++shown;
    }
    if (sys::g_consoleRow > kMenuLines) top = kMenuLines - shown;

    input::Reset();
    auto moveTo = [&](u32 newLine) {
        sys::SetConsoleCursor(u8(top + line + 1), 0);
        ClearCell();
        line = newLine;
        sys::SetConsoleCursor(u8(top + line + 1), 0);
        PutChar(kMenuCursor);
    };
    sys::SetConsoleCursor(u8(top + line + 1), 0);
    PutChar(kMenuCursor);
    const u32 last = count - 1;
    for (;;) {
        sys::WaitFrameStart();
        input::Update();
        const u16 pressed = input::g_pressed;
        if (pressed & (gba::KEY_A | gba::KEY_START)) break;
        if (pressed & gba::KEY_DOWN) {
            if (first + line >= last) continue;
            if (line <= 16) {
                moveTo(line + 1);
            } else {
                // Scroll the options up a line under a redrawn title.
                sys::SetConsoleCursor(u8(top + line + 1), 0);
                ClearCell();
                ScrollUp(1);
                sys::SetConsoleCursor(0, 0);
                ClearRow();
                Print(title);
                if (top) --top;
                ++first;
                sys::SetConsoleCursor(kMenuLines, 0);
                Print("  ");
                PrintClipped(options[first + 17]);
                sys::SetConsoleCursor(u8(top + line + 1), 0);
                PutChar(kMenuCursor);
            }
        } else if (pressed & gba::KEY_UP) {
            if (line != 0) {
                if (first + line != 0) moveTo(line - 1);
            } else if (first != 0) {
                // Scroll the options down a line.
                const u8 cursorRow = u8(top + 1);
                sys::SetConsoleCursor(cursorRow, 0);
                ClearCell();
                --first;
                ScrollDown(1);
                sys::SetConsoleCursor(0, 0);
                Print(title);
                sys::SetConsoleCursor(1, 0);
                ClearRow();
                Print("  ");
                PrintClipped(options[first]);
                sys::SetConsoleCursor(kRows - 1, 0);
                ClearRow();
                sys::SetConsoleCursor(cursorRow, 0);
                PutChar(kMenuCursor);
            }
        }
    }
    sys::SetConsoleCursor(u8(top + shown + 1), 0);
    return s32(first + line);
}

// 0x08000c90: open the console on the main debug menu. Nothing in this build
// calls it.
void DebugScreen() {
    OpenDebugConsole();
    Print("Player Debug Screen\n");
    Print("Built: Dec 14 2005\n");
    Print("------------------------------\n");
    DebugMainMenu();
    CloseDebugConsole();
}

}  // namespace game
