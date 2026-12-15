// The task list (0x0805fb1c..0x0805fbdc), two handle-table wrappers and the
// EEPROM save backend (0x0805fbf8..0x0805feb0; never used: the game saves
// through src/system).
#include "game/display.hpp"
#include "game/engine.hpp"

namespace game {

TaskList* gTasks;  // 0x02000024

// src/engine/task_manager.cpp (the ROM passes the list's +4).
void InitTaskManager(TaskList* list);     // 0x08063850
void ShutdownTaskManager(TaskList* list); // 0x080638d4
void RunTaskManager(TaskList* list);      // 0x08063a48

TaskList::TaskList() { InitTaskManager(this); }
TaskList::~TaskList() { ShutdownTaskManager(this); }  // 0x0805fb30

// Run every task. When only the first task touched the palette this frame,
// the sprite palette is first restored from its loaded copy.
void TaskList::Run() {  // 0x0805fb50
    Task* first = table->tasks[0];
    if (first->flags & 1) {
        first->flags &= ~1;
        bool other = false;
        for (u32 i = 1; i < table->count; ++i) {
            if (table->tasks[i]->flags & 1) {
                other = true;
                break;
            }
        }
        if (!other) {
            flags |= 2;
            MemCopy(spritePalette, baseSpritePalette, 0x200);
            flags &= ~2;
        }
        objDirty = 0xffff;
    }
    RunTaskManager(this);
}

void RunTasks() { gTasks->Run(); }

// 0x0805fbdc / 0x0805fbec: methods of an unnamed object that only forward to
// CreateHandleTables(count) and DestroyHandleTables().

// ---------------------------------------------------------------------------
// EEPROM (vtable 0x020060a4: only its destructor 0x0805fc18). Reads and
// writes go through 8-byte blocks with interrupts off (REG_IME 0x04000208).

// The EEPROM driver is in src/engine/backup.cpp.

class Eeprom {
 public:
    explicit Eeprom(u16 size) { EepromInit(size); }  // 0x0805fbf8
    virtual ~Eeprom() {}                              // 0x0805fc18
    bool Write(u32* address, const u8* src, u32 size);  // 0x0805fc5c
    bool Read(u32* address, u8* dst, u32 size);         // 0x0805fdac
};

extern u32 gEepromState;  // 0x030029bc
extern u8* gEepromDma;    // 0x0300299c
// 0x0805fc38: SetBackupTimerInterrupt(3, &handler slot 0x030029bc);
// 0x0805fc50: 0x0300299c->+0x20 = *in. Both unreferenced.

namespace {
volatile u16& Ime() { return *reinterpret_cast<volatile u16*>(0x04000208); }
}

// Up to 8 tries. A partial block is read first so the bytes around the
// write survive. A failed try starts again from the first byte, at the
// address the last good block left (as the ROM does).
bool Eeprom::Write(u32* address, const u8* src, u32 size) {  // 0x0805fc5c
    u16 ime = Ime();
    Ime() = 0;
    bool ok = true;
    for (u32 attempt = 0; attempt < 8; ++attempt) {
        ok = true;
        const u8* p = src;
        u32 left = size;
        while (left != 0) {
            u16 block = u16(*address >> 3);
            u32 from = *address & 7;
            u32 to = from + left > 8 ? 8 : from + left;
            u16 words[4];
            u8* buf = reinterpret_cast<u8*>(words);
            if (from != 0 || to != 8) EepromReadBlock(block, words);
            for (u32 i = 0; i < 8; ++i)
                if (i >= from && i < to) buf[i] = *p++;
            if (EepromWriteBlock(block, words) != 0 || EepromVerifyBlock(block, words) != 0) {
                ok = false;
                break;
            }
            left -= to - from;
            *address += to - from;
        }
        if (ok) break;
    }
    Ime() = ime;
    return ok;
}

bool Eeprom::Read(u32* address, u8* dst, u32 size) {  // 0x0805fdac
    u16 ime = Ime();
    Ime() = 0;
    bool ok = true;
    while (size != 0 && ok) {
        u32 from = *address & 7;
        u32 to = from + size > 8 ? 8 : from + size;
        u16 words[4];
        const u8* buf = reinterpret_cast<const u8*>(words);
        if (EepromReadBlock(u16(*address >> 3), words) != 0) {
            ok = false;
            break;
        }
        for (u32 i = 0; i < 8; ++i)
            if (i >= from && i < to) *dst++ = buf[i];
        size -= to - from;
        *address += to - from;
    }
    Ime() = ime;
    return ok;
}

}  // namespace game
