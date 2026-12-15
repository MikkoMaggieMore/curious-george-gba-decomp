// EngineScreen (0x0805eb50..0x0805f248), the base of every screen, and the
// two engine screens built on it: MapScreen and PictureScreen.
#include "game/screen.hpp"
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------------------
// EngineScreen

EngineScreen::EngineScreen() : EngineListObject(0x80) { InitList(&listeners_); }  // 0x0805eb50

EngineScreen::~EngineScreen() { DestroyList(&listeners_); }  // 0x0805eb98

void EngineScreen::Update() {  // 0x0805ebcc
    (this->*handler_)();
    if (delay_ != 0) {
        --delay_;
        return;
    }
    if (timer_ != 0 && --timer_ == 0) OnTimer();
    if (handler_ != &EngineScreen::Stopped) {
        const KeyChannel& keys = gKeypad->local;
        u16 held = keys.held, released = keys.released;
        if (keys.pressed != 0 && !inputLocked_) {
            u16 k = keys.pressed;
            OnKeyPressed(&k);
        }
        if (held != 0 && !inputLocked_) OnKeyHeld(&held);
        if (released != 0 && !inputLocked_) OnKeyReleased(&released);
    }
    if (!dead_) Tick();
}

void EngineScreen::Starting() {  // 0x0805efe4
    OnStart();
    if (handler_ == &EngineScreen::Starting) SetIdle();
}

void EngineScreen::Open() {  // 0x0805ed60
    closing_ = 1;
    handler_ = &EngineScreen::Opening;
}

void EngineScreen::Close() {  // 0x0805ed78
    closing_ = 1;
    handler_ = &EngineScreen::Stopped;
}

void EngineScreen::CloseTo(const Rgb15* colour) {  // 0x0805edd0
    (void)colour;
    handler_ = &EngineScreen::Stopped;
}

void EngineScreen::CloseToWhite() {  // 0x0805ed90
    closing_ = 1;
    Rgb15 white = 0x7fff;  // copied from 0x083db844
    CloseTo(&white);
}

// Each listener's slot 0 gets the screen (in r1; ScreenListener ignores it).
void EngineScreen::NotifyListeners() {  // 0x0805edec
    listeners_.ForEach([](void* l) { static_cast<ScreenListener*>(l)->OnScreenDone(); });
}

void EngineScreen::Finish() {  // 0x0805ed38
    OnKilled();
    NotifyListeners();
    Kill();
}

// ---------------------------------------------------------------------------
// MapScreen

MapScreen::MapScreen() { LockInput(); }  // 0x0805f028

MapScreen::~MapScreen() {  // 0x0805f054
    if (mapLoaded_) UnloadMap();
}

void MapScreen::LoadMap(u32 mode, u32 level) {  // 0x0805f090
    gDisplay->LoadMap(mode, level, 0, 0, true);
    RunTasks();  // 0x0805fb50
    WaitForVBlank();  // 0x080671a0
    mapLoaded_ = 1;
    level_ = level;
}

void MapScreen::UnloadMap() {  // 0x0805f0d4
    if (mapLoaded_) gDisplay->UnloadMap();
    mapLoaded_ = 0;
}

void MapScreen::StartAutoScrollX(u8 layer, Fixed speed) {  // 0x0805f0f8
    BackgroundLayer* bg = gDisplay->map.layers[layer];
    bg->EnableAutoScrollX();
    bg->SetAutoScrollSpeedX(speed);
}

void MapScreen::StopAutoScrollX(u8 layer) { gDisplay->map.layers[layer]->DisableAutoScrollX(); }  // 0x0805f120

void MapScreen::StartAutoScrollY(u8 layer, Fixed speed) {  // 0x0805f13c
    BackgroundLayer* bg = gDisplay->map.layers[layer];
    bg->EnableAutoScrollY();
    bg->SetAutoScrollSpeedY(speed);
}

void MapScreen::StopAutoScrollY(u8 layer) { gDisplay->map.layers[layer]->DisableAutoScrollY(); }  // 0x0805f164

// ---------------------------------------------------------------------------
// PictureScreen

PictureScreen::PictureScreen(u32 unused, u32 level) : pictureLevel_(level) { (void)unused; }  // 0x0805f180

void PictureScreen::OnStart() {  // 0x0805f19c
    LoadMap(mode_, pictureLevel_);
    Open();
}

void PictureScreen::OnClosed() {  // 0x0805f1ec
    UnloadMap();
    Finish();
}

void PictureScreen::OnKeyPressed(const u16* keys) {  // 0x0805f1c0
    if (*keys & 8) {  // Start
        Close();
        LockInput();
    }
}

}  // namespace game
