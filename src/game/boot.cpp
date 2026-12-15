// Start-up and the per-frame handlers: AgbMain (0x0801b558) and
// 0x0801e4d8..0x0801e93e. Hand-converted from the ROM.
#include "game/display.hpp"
#include "game/engine.hpp"
#include "game/game_flow.hpp"
#include "game/sound.hpp"
#include "game/sprite.hpp"
#include "system/misc.hpp"
#include "gba/hardware.hpp"
#include "system/runtime.hpp"

namespace game {

// ---------------------------------------------------------------- engine
// Engine pieces only start-up touches (names inferred from what they do).
void InitInterrupts();            // 0x080510cc (src/engine/runtime_helpers.cpp)
void* VramAllocator();            // 0x08069acc
void InitVramAllocator(void* a, u32 blocks);  // 0x0805fbdc
void CreateMusicPlayer(u32 config);  // 0x08060a58
bool InitObjectPool(u32 size);    // 0x08052b4c (src/engine/object_pool.cpp)
void CreateKeypad();              // 0x08058a64 (src/engine/keypad.cpp)
u32  FrameCounter();              // 0x0805010c: VBlanks so far (src/engine/runtime_helpers.cpp)
u8   SoundMasterVolume();         // 0x08069abc (src/engine/out_of_line.cpp)
u8   SoundMusicVolume();          // 0x08069aac
extern u32 gVBlankCount;          // 0x03001f60, counted by VBlankCopy

// Objects made at start-up whose classes are not modelled (sizes in bytes).
void* MakeTextBanks();            // new TextBanks (0x080612b4): 0x0200097c
void* MakeLevelDataTable();       // new LevelData (0x080612f8): 0x020004f4

void SetLevelDataBank(u32 bank);  // 0x08061318 on 0x020004f4

namespace {
// ---- the VBlank interrupt
// Priority 0: stop the sound timer and let other interrupts in.
void VBlankBegin() {  // 0x0801e834
    REG_TM3CNT_H &= ~0x80;
    REG_IME |= 1;
}
// Priority 2: sprites to OAM, the background layers, the palettes.
void VBlankCopy() {  // 0x0801e854
    if (SpriteBank* bank = gSpriteManager->bank) bank->VBlank();  // 0x08064440
    if (gDisplay->loaded) {
        AnimateMapObjects(&gDisplay->map);  // 0x08063120
        gDisplay->map.ApplyScroll();        // 0x080625fe
    }
    gTasks->Flush();  // 0x08063938
    ++gVBlankCount;   // the frame counter (0x03001f60)
}
// Priority 4: restart the sound timer.
void VBlankEnd() { REG_TM3CNT_H |= 0x80; }  // 0x0801e8a8

// ---- the sound timer interrupt (0x0801e8b8): mix, and step the volume
// fades one unit at a time.
void SoundTick() {
    SoundDriverTimer();
    REG_IME |= 1;
    StepVolumeFades();
}

// ---- the main loop
void FrameBegin() { gFramePacer->frameStart = FrameCounter(); }  // 0x0801e7d8, priority 0

void FrameUpdate() {  // 0x0801e78c, priority 1
    UpdateObjectsNow();
    gDisplay->RespawnRefresh();
    DrawSprites();
    RunTasks();
    gScreenFader->Update();
}

// Priority 4: delete what was killed, then wait out the rest of the frame.
void FrameEnd() {  // 0x0801e7ec
    FlushKilledObjects();
    FramePacer* pacer = gFramePacer;
    pacer->overran = FrameCounter() != pacer->frameStart;
    while (s32(FrameCounter() - pacer->frameStart) < s32(pacer->frameLength)) WaitForVBlank();
}
}  // namespace

void StepVolumeFades() {
    MusicPlayer* p = gMusicPlayer;
    if (p->masterFading) {
        u8 v = SoundMasterVolume();
        if (v < p->targetMaster) SetMasterVolume(v + 1);
        else if (v > p->targetMaster) SetMasterVolume(v - 1);
        else p->masterFading = 0;
    }
    if (p->fading) {
        u8 v = SoundMusicVolume();
        if (v < p->targetVolume) SetMusicVolume(v + 1);
        else if (v > p->targetVolume) SetMusicVolume(v - 1);
        else p->fading = 0;
    }
    if (p->enabled) SoundDriverUpdate();
}

// 0x0801e560: make the engine's singletons.
void CreateSystems() {
    sys::EnableConsoleVramBackup();  // the debug console keeps the screen
    InitVramAllocator(VramAllocator(), 0x200);
    CreateMusicPlayer(4);
    MakeTextBanks();
    MakeLevelDataTable();
    gTasks = new TaskList;
    gScreenFader = new ScreenFader;
    gUpdateLists = new UpdateList;
    gSpriteManager = new SpriteManager;
    InitSpriteResources();
    // The display state (0x50 bytes). The part at +0x48 had vtable 0x02005d9c,
    // whose only slot RefreshDisplay() now calls directly.
    gDisplay = static_cast<Display*>(operator new(0x50));
    u8* d = reinterpret_cast<u8*>(gDisplay);
    *reinterpret_cast<const void**>(d + 0x4c) = nullptr;
    *reinterpret_cast<s32*>(d + 4) = -1;
    *reinterpret_cast<s32*>(d + 8) = -1;
    d[0x48] = 0;
    InitObjectPool(0x1000);
    CreateKeypad();
    gMusicController = new (PoolAlloc(SizedFor<MusicController, 0x5c>())) MusicController;
}

// 0x0801e640: sound on, text bank 7, the screen black, blending set up.
void SetUpSystems() {
    MusicPlayer* p = gMusicPlayer;
    SoundDriverStart();
    p->enabled = 1;
    CreateEffectPlayer(12, 6);  // 0x08064db4
    const u8 volume = SoundValue1c();
    p = gMusicPlayer;
    p->masterFading = 0;
    p->targetMaster = volume;
    SetMasterVolume(volume);
    SetLevelDataBank(2);
    SelectTextBank(7);
    gScreenFader->FadeToColour(0, 0x7fff);
    gSpriteManager->bank = new SpriteBank(3, 0, 0x80);  // 0x0805ea54
    gKeypad->SetMode(Keypad::kLive);
    gVBlankCount = 0;
    SetBlendMode(1);
    SetBlendLayer(1, 2);
    SetBlendLayer(2, 2);
    SetBlendLayer(3, 2);
    SetBlendSprites(2);
    REG_DISPCNT |= 0x1000;  // sprites on
}

// 0x0801e708
void InstallHandlers() {
    VBlankHandlers()->Add(&VBlankBegin, 0);
    VBlankHandlers()->Add(&VBlankCopy, 2);
    VBlankHandlers()->Add(&VBlankEnd, 4);
    TimerHandlers()->Add(&SoundTick, 1);
    MainLoopHandlers()->Add(&FrameBegin, 0);
    MainLoopHandlers()->Add(&FrameUpdate, 1);
    MainLoopHandlers()->Add(&FrameEnd, 4);
}

// 0x0801e4d8
void InitGame() {
    InitInterrupts();
    CreateSystems();
    SetUpSystems();
    InstallHandlers();
    VBlankHandlers()->Run();
    TimerHandlers()->Run();
    WaitForVBlank();
    Random::Instance();  // seeded with 0x10dcd, 0x1117
    REG_IME |= 1;
}

void EmptyStub0801e55c() {}  // 0x0801e55c: called on the way out

}  // namespace game

// 0x0801b558
extern "C" void AgbMain() {
    using namespace game;
    rt::HardwareInit();
    FramePacer::Create();
    InitGame();
    Save();
    GameFlow::Create();
    gGameFlow->Start();
    MainLoopHandlers()->Run();  // returns only when the game stops
    gGameFlow->Stop();
    GameFlow::Destroy();
    DestroySave();
    EmptyStub0801e55c();
    FramePacer::Destroy();
    rt::CallAtExit();
}
