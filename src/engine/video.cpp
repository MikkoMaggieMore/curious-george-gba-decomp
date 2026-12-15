// The music player object (0x08060a58..0x08060b14), mode-4 bitmap helpers
// (0x08060b14..0x08060b9c, never called), blending and background enables
// (0x08060b9c..0x08060de0).
#include "game/display.hpp"
#include "game/sound.hpp"
#include "gba/hardware.hpp"

namespace game {

MusicPlayer* gMusicPlayer;  // 0x0300213c


// ---------------------------------------------------------------------------
// Music player

static MusicPlayer* NewMusicPlayer(u32 config) {  // 0x08060aa0 (constructor)
    MusicPlayer* p = static_cast<MusicPlayer*>(operator new(sizeof(MusicPlayer)));
    *reinterpret_cast<u32*>(p->unknown_00) = config;
    p->playing = 0;
    p->song = 0;
    p->masterFading = 0;
    p->targetMaster = 0;
    p->fading = 0;
    p->targetVolume = 0;
    p->enabled = 1;
    return p;
}

void CreateMusicPlayer(u32 config) {  // 0x08060a58
    if (gMusicPlayer) return;
    InitSoundDriver(config, 0);  // the ROM leaves r1 (the rate) as it was
    gMusicPlayer = NewMusicPlayer(config);
}

void DestroyMusicPlayer() {  // 0x08060a84
    if (gMusicPlayer) {
        operator delete(gMusicPlayer);
        gMusicPlayer = nullptr;
    }
}

// 0x08060ab8 (never called): fade both the music and the master volume out.
void FadeOutAllSound() {
    gMusicPlayer->fading = 1;
    gMusicPlayer->targetVolume = 0;
    gMusicPlayer->masterFading = 1;
    gMusicPlayer->targetMaster = 0;
}

bool SoundFadesDone(const MusicPlayer* p) { return !p->masterFading && !p->fading; }  // 0x08060ad4

void ResetMasterVolume(MusicPlayer* p) {  // 0x08060af0
    p->masterFading = 0;
    p->targetMaster = 64;
    SetMasterVolume(64);
}

void MusicPlayer::SetEffectPitch(SoundHandle h, s16 v) { SetSoundPitch(h, u16(v)); }  // 0x08060b04

// ---------------------------------------------------------------------------
// Mode 4 (never called)

void EnterBitmapMode() {  // 0x08060b14: mode 4, BG2 unscaled, BG2 on
    REG_DISPCNT = (REG_DISPCNT & ~7u) | 4;
    REG_BG2PA = 0x100;
    REG_BG2PB = 0;
    REG_BG2PC = 0;
    REG_BG2PD = 0x100;
    REG_BG2X = 0;
    REG_BG2Y = 0;
    REG_DISPCNT |= 0x400;
}

void FlipBitmapPage() { REG_DISPCNT ^= 0x10; }  // 0x08060b60

u8* BitmapBackBuffer() {  // 0x08060b70: the page not shown
    u32 shown = (REG_DISPCNT >> 4) & 1;
    return reinterpret_cast<u8*>(0x06000000 + (1 - shown) * 0xa000);
}

u16* PaletteRam() { return reinterpret_cast<u16*>(0x05000000); }  // 0x08060b94

// ---------------------------------------------------------------------------
// Blending

void SetBlendAlpha(u8 evb, u8 eva) { REG_BLDALPHA = u16(evb << 8 | eva); }  // 0x08060b9c

void SetBlendMode(u32 mode) {  // 0x08060bb0
    if (mode == 1) REG_BLDCNT = 0x40;
    else if (mode == 0) REG_BLDCNT = 0;
}

namespace {
u16 LayerBlendBits(u8 layer, u8 target) {
    if (layer > 3) return 0;
    if (target == 1) return u16(1u << layer);      // first target
    if (target == 2) return u16(0x100u << layer);  // second target
    return 0;
}
}  // namespace

void SetBlendLayer(u8 layer, u8 target) { REG_BLDCNT |= LayerBlendBits(layer, target); }   // 0x08060bd4
void SetBlendSprites(u8 target) {  // 0x08060c50
    REG_BLDCNT |= target == 1 ? 0x10 : target == 2 ? 0x1000 : 0;
}
void ClearBlendLayer(u8 layer, u8 target) { REG_BLDCNT &= ~LayerBlendBits(layer, target); }  // 0x08060c78

// ---------------------------------------------------------------------------
// Background layer enables (REG_DISPCNT bits 8..11)

void EnableLayer(u8 layer) {  // 0x08060cf4
    if (layer <= 3) REG_DISPCNT |= 0x100u << layer;
}

void DisableLayer(u8 layer) {  // 0x08060d48
    if (layer <= 3) REG_DISPCNT &= ~(0x100u << layer);
}

bool IsLayerEnabled(u8 layer) {  // 0x08060d9c
    if (layer > 3) return false;
    return (REG_DISPCNT >> (8 + layer)) & 1;
}

}  // namespace game
