// The music controller, the sound-effect helpers (0x0800aa4c..0x0800be84) and
// the particle trail (0x0800bedc..0x0800c16c). Hand-converted from the ROM.
#include "game/sound.hpp"
#include "game/side_scrolling_creature.hpp"  // ParticleTrail
#include "game/sprite.hpp"
#include "game/world.hpp"

namespace game {

MusicController* gMusicController;  // 0x02000760

// Settings and per-frame state of the sound helpers (IWRAM).
u8  gMusicVolume;              // 0x03002048 the player's music volume setting
static u16 gAmbientTimer;      // 0x0300204a frames to the next jungle sound
static u8  gSoundCooldown[5];  // 0x0300204c..0x03002050 per PlaySound channel
SoundHandle gLevelLoopSound;   // 0x03002054 stopped when the level music changes
static u8  gPickupSoundUsed[8];  // 0x03002058 banana sounds already used this round

// ------------------------------------------------------------------ MusicController
const MusicController::SM::State MusicController::kFadingDownOldSongState = {
    &MusicController::FadingDownOldSongState_Enter, &MusicController::FadingDownOldSongState_Update,
    &MusicController::FadingDownOldSongState_Exit, "FadingDownOldSongState"};
const MusicController::SM::State MusicController::kCreateNewSongState = {
    &MusicController::CreateNewSongState_Enter, &MusicController::CreateNewSongState_Update,
    &MusicController::CreateNewSongState_Exit, "CreateNewSongState"};
const MusicController::SM::State MusicController::kIdleState = {
    &MusicController::IdleState_Enter, &MusicController::IdleState_Update,
    &MusicController::IdleState_Exit, "IdleState"};

MusicController::MusicController() : EngineListObject(0x80) {
    sm_.Start(this, kIdleState);
}

void MusicController::PlaySong(u32 song, u8 volume, u8 fadeTo) {
    stopping_ = 0;
    volume_ = volume;
    fadeTo_ = fadeTo;
    song_ = song;
    OnResume();
    pauseCount_ = 0;
    MusicPlayer* music = gMusicPlayer;
    if (!music->playing) {
        sm_.Change(this, kCreateNewSongState);
    } else if (music->song == song) {
        // Already playing: just move to the new volume.
        music->fading = 0;
        music->targetVolume = volume_;
        SetMusicVolume(volume_);
        sm_.Change(this, kIdleState);
    } else {
        sm_.Change(this, kFadingDownOldSongState);
    }
}

void MusicController::StopMusic(u8 fadeTo) {
    stopping_ = 1;
    volume_ = 0;
    fadeTo_ = fadeTo;
    song_ = 0;
    Resume();
    if (!gMusicPlayer->playing) sm_.Change(this, kIdleState);
    else sm_.Change(this, kFadingDownOldSongState);
}

void MusicController::EndFadeNow() {
    MusicPlayer* music = gMusicPlayer;
    if (MusicFadeRunning()) {
        CancelMusicFadeNow();
        music->playing = 0;
        music->fading = 0;
    }
}

void MusicController::FadingDownOldSongState_Enter() {
    gMusicPlayer->fading = 1;
    gMusicPlayer->targetVolume = fadeTo_;
}

void MusicController::FadingDownOldSongState_Update() {
    if (!gMusicPlayer->fading) sm_.Change(this, kCreateNewSongState);
}

void MusicController::FadingDownOldSongState_Exit() {
    if (fadeTo_ == 0) EndFadeNow();
}

void MusicController::CreateNewSongState_Update() {
    MusicPlayer* music = gMusicPlayer;
    if (!stopping_) {
        const u32 song = song_;
        if (music->enabled && (!music->IsPlaying() || music->CurrentSong() != song)) {
            if (music->IsPlaying()) music->Stop();
            music->playing = 1;
            music->song = song;
            StartSong(song);
        }
        gMusicPlayer->fading = 0;
        gMusicPlayer->targetVolume = volume_;
        SetMusicVolume(volume_);
    } else {
        EndFadeNow();
    }
    sm_.Change(this, kIdleState);
}

// ------------------------------------------------------------------ music
u8 ApplyMusicVolume(u8 setting) {
    const u8 before = DriverMusicVolume();
    if (setting <= MaxMusicVolume()) {
        gMusicVolume = setting;
        gMusicPlayer->fading = 0;
        gMusicPlayer->targetVolume = setting;
        SetMusicVolume(setting);
    }
    return before;
}

u8 MusicVolumeSetting() { return gMusicVolume; }

void PlaySong(u32 song) { gMusicController->PlaySong(song, gMusicVolume, 0); }
void StopSong() { gMusicController->StopMusic(0); }

// Songs by level resource; -1 for silence (0x0800b680's jump table at
// 0x0800b6ac). The title and menu screens play song 0.
static s32 LevelSong(u8 level) {
    if (level < 5 || level > 0x3f) return -1;
    switch (level) {
    case 0x0e: case 0x0f: case 0x10: case 0x11:
        return 6;
    case 0x1b: case 0x1c: case 0x1d: case 0x1e: case 0x36: case 0x38: case 0x3d:
        return -1;
    case 0x1f: case 0x20: case 0x21: case 0x2b: case 0x2c: case 0x2d:
        return 2;
    case 0x22: case 0x23: case 0x29: case 0x2a: case 0x2e: case 0x31:
        return 5;
    case 0x24: case 0x25: case 0x26: case 0x2f:
        return 3;
    case 0x27: case 0x28: case 0x30:
        return 4;
    case 0x32: case 0x33: case 0x34: case 0x35: case 0x37: case 0x39: case 0x3a:
    case 0x3b: case 0x3c: case 0x3e:
        return 0;
    default:
        return 1;
    }
}

void PlayLevelMusic(u8 level) {
    StopSound(&gLevelLoopSound);
    const s32 song = LevelSong(level);
    if (song == -1) {
        StopSong();
    } else {
        ApplyMusicVolume(50);
        PlaySong(u32(song));
    }
}

// The end and death songs start 10 below the volume setting.
void PlayEndSong() { gMusicController->PlaySong(6, gMusicVolume, u8(gMusicVolume - 10)); }
void PlayDeathSong() { gMusicController->PlaySong(7, gMusicVolume, u8(gMusicVolume - 10)); }

// ------------------------------------------------------------------ sound effects
SoundHandle PlaySound(s32 sound, s8 channel) {
    if (sound == -1) return nullptr;
    if (channel != -1) {
        if (gSoundCooldown[channel]) return nullptr;
        gSoundCooldown[channel] = 8;
    }
    if (!gMusicPlayer->enabled) return nullptr;
    return DriverPlaySound(sound, 0xff, 0);
}

void StopSound(SoundHandle* handle) {
    if (*handle) {
        DriverStopSound(*handle);
        *handle = nullptr;
    }
}

static s32 PickOne(const s32* sounds, s32 count) {
    return sounds[Random::Instance()->Range(0, count - 1)];
}

SoundHandle PlayGameSound(u8 id) {
    static const s32 kSounds9[3] = {0x1f, 0x20, 0x21};   // 0x0806ae84
    static const s32 kSounds11[3] = {0x25, 0x26, 0x27};  // 0x0806ae90
    switch (id) {
    case 3:    return PlaySound(0x13, -1);
    case 4:    return PlaySound(0x14, -1);
    case 5:    return PlaySound(0x15, -1);
    case 6:    return PlaySound(0x16, -1);
    case 7:    return PlaySound(0x1d, -1);
    case 8:    return PlaySound(0x1e, -1);
    case 9:    return PlaySound(PickOne(kSounds9, 3), -1);
    case 10:   return PlaySound(0x23, -1);
    case 11:   return PlaySound(PickOne(kSounds11, 3), -1);
    case 12:   return PlaySound(0x2e, -1);
    case 13:   return PlaySound(0x28, -1);
    case 14:   return PlaySound(0x29, -1);
    case 16:   return PlaySound(0x2b, -1);
    case 17:   return PlaySound(0x2a, -1);
    default:   return nullptr;
    }
}

void PlayPickupSound(u16 resource, s32 variant) {
    switch (resource) {
    case 0x4d: PlaySound(0x1a, -1); return;
    case 0x4e: {  // banana: one of eight, not repeating until all have played
        u32 v;
        if (s16(variant) == -1) {
            s32 tries = 0;
            do {
                if (tries == 8) {
                    for (s32 i = 0; i < 8; ++i) gPickupSoundUsed[i] = 0;
                    tries = 0;
                }
                v = u8(Random::Instance()->Range(0, 7));
            } while (gPickupSoundUsed[v] && ++tries < 9);
            gPickupSoundUsed[v] = 1;
        } else {
            v = u8(variant);
        }
        PlaySound(v < 8 ? s32(10 + v) : 0x2d, -1);
        return;
    }
    case 0x50: PlaySound(0x2c, -1); return;
    case 0x51: PlaySound(0x1b, -1); return;
    case 0x52: PlaySound(0x1c, -1); return;
    case 0x53: PlaySound(0x2d, -1); return;
    default:   return;
    }
}

SoundHandle PlayAppearSound(bool appearing) { return PlaySound(appearing ? 0x17 : 0x18, -1); }

void PlayMenuSound(u8 which) {
    s32 sound;
    switch (which) {
    case 0:    sound = 0; break;
    case 2:    sound = 1; break;
    case 3:    sound = 2; break;
    case 0xc:  sound = 0x38; break;
    default:   return;
    }
    PlaySound(sound, 1);
}

SoundHandle PlayObjectSound(u8 which) {
    if (which >= 0x13) return nullptr;
    return PlaySound(which == 0 ? 0x12 : 0x30 + which, -1);
}

void TickSoundCooldowns() {
    for (u8& c : gSoundCooldown)
        if (c) --c;
}

void UpdateAmbientSounds() {
    if (gAmbientTimer == 0) {
        gAmbientTimer = u16(Random::Instance()->Range(0, 599) + 600);
    } else if (--gAmbientTimer == 0) {
        PlayAmbientSound();
    }
    TickSoundCooldowns();
}

// Jungle sounds by level resource (the ROM indexes the tails of one string,
// "FGHIJKLMNOPQRSTUV", for the sound ids).
void PlayAmbientSound() {
    static const u8 kSoundsA[6] = {0x51, 0x52, 0x53, 0x54, 0x55, 0x56};
    static const u8 kSoundsB[6] = {0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b};
    static const u8 kSoundsC[5] = {0x4c, 0x4d, 0x4e, 0x4f, 0x50};
    const u8* sounds = nullptr;
    s32 count = 0;
    switch (LevelResource(gSession->level)) {
    case 0x1f: case 0x20: case 0x21:
    case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c:
        sounds = kSoundsA; count = 6; break;
    case 0x22: case 0x23:
        sounds = kSoundsB; count = 6; break;
    case 0x24: case 0x25: case 0x26:
        sounds = kSoundsC; count = 5; break;
    default:
        return;
    }
    PlaySound(sounds[Random::Instance()->Range(0, count - 1)], -1);
}

// ------------------------------------------------------------------ ParticleTrail
ParticleTrail::ParticleTrail(Sprite* source, s32 count, u16 rate)
    : source_(source), count_(count), rate_(rate), phase_(0) {
    for (s32 i = 0; i < count_; ++i) {
        Sprite* copy = Sprite::Create(source_->oam()->resource, 0, 0, true);
        copies_[i] = copy;
        copy->SetHidden(true);
        copy->oam()->flags |= Sprite::kFlag40;
        copy->oam()->layer = source_->oam()->layer;
        copy->oam()->layerIndex = source_->oam()->layerIndex;
    }
    next_ = 0;
    stopping = false;
}

ParticleTrail::~ParticleTrail() {
    for (s32 i = 0; i < count_; ++i)
        if (copies_[i]) copies_[i]->Release();
}

// Every 0x10000/rate frames, drop the next copy where the source is now, with
// its frame and facing, frozen.
void ParticleTrail::Update() {
    const u32 sum = u32(phase_) + rate_;
    phase_ = u16(sum);
    if (sum <= 0xffff) return;
    Sprite* copy = copies_[next_];
    copy->SetFixedPosition(source_->x(), source_->y());
    copy->SetAnimation(source_->Animation());
    copy->SetFrame(source_->Frame());
    SpriteOam* oam = copy->oam();
    oam->flags = (oam->flags & ~Sprite::kFlipped) | (source_->oam()->flags & Sprite::kFlipped);
    copy->SetHidden(stopping);
    copy->Hold();
    if (++next_ >= u32(count_)) next_ = 0;
}

void ParticleTrail::Pause() {
    if (source_) source_->HideCounted();
    for (s32 i = 0; i < count_; ++i) copies_[i]->HideCounted();
}

void ParticleTrail::Resume() {
    if (source_) source_->ShowCounted();
    for (s32 i = 0; i < count_; ++i) copies_[i]->ShowCounted();
}

}  // namespace game
