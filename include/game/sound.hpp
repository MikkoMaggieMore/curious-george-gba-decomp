// Sound effects and the ambient-sound object. Hand-converted from the ROM; see
// src/game/sound.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/placed_timer.hpp"  // Countdown

namespace game {

// ------------------------------------------------------------------ sound driver
using SoundHandle = void*;
// 0x0800b5a8: play a sound effect (sound -1: none). channel (0..4, -1 none) is
// a cooldown slot: while its 8-frame cooldown runs, the sound is not played.
SoundHandle PlaySound(s32 sound, s8 channel);
void PlayDeathSong();  // 0x0800b7f8: song 7 on the music player (inferred: the death tune)
void PlayEndSong();    // 0x0800b7d4: song 6 (level complete, game end)
void StopSound(SoundHandle* handle);               // 0x0800b624: stops it if set, then clears it
// The sound driver (src/engine/sound_driver.cpp): `arg` orders the mix.
bool InitSoundDriver(u32 resource, u32 rate);      // 0x08064c00
void CreateEffectPlayer(u32 channels, u8 divisor); // 0x08064db4
void SoundDriverTimer();                           // 0x08064e40: timer 2 interrupt
void SoundDriverUpdate();                          // 0x080654b8: once a frame
bool SetMasterVolume(u8 volume);                   // 0x08065188
bool SetSoundPitch(SoundHandle handle, u16 period);  // 0x08065096
bool EndSoundLoop(SoundHandle handle);             // 0x080650c2
SoundHandle DriverPlaySound(s32 sound, u8 volume, u8 arg);  // 0x08064eac on the sound driver
bool DriverStopSound(SoundHandle handle);          // 0x0806500a
u8   DriverMusicVolume();                          // 0x08065164
// 0x0806524c: stop every sound effect (called when a level ends).
void DriverStopAllSounds();
// 0x0800bb44: the appear (0x17) or disappear (0x18) sound of the cloud effect
// (0x0800cfxx / 0x0800d1d4).
SoundHandle PlayAppearSound(bool appearing);
// 0x0800bb64: a hit sound for SideScrollingBasicDamagable; plays nothing.
inline SoundHandle PlayHitSound(u8) { return nullptr; }
inline u8 MaxMusicVolume() { return 50; }  // 0x0800b59c
inline u8 SoundValue1c() { return 0x1c; }  // 0x0800b5a4 (no callers found)
// 0x0800b81c: one of the game's 18 sound effects by number (3..0x11; others
// play nothing). Names of the ones the player uses are inferred: 8 jump,
// 9 / 10 land (on grass), 0xd clock ticking, 0xe time up.
SoundHandle PlayGameSound(u8 id);
bool IsSoundPlaying(SoundHandle handle);           // 0x08064f9e
void SetSoundVolume(SoundHandle handle, u8 volume);  // 0x08065026
u8   MasterVolume();                               // 0x080651aa
// 0x0800bbb0: menu sounds (0 move, 2 and 3 confirm; others exist).
void PlayMenuSound(u8 which);
// 0x0800bbec: object sound effects by number (0..18; each maps to a sound id).
SoundHandle PlayObjectSound(u8 which);
// 0x0800b9a4: the sound a pickup makes when collected, by its sprite resource;
// variant -1 picks one of the 8 at random without repeats (banana resource 0x4e).
void PlayPickupSound(u16 resource, s32 variant);
// 0x0800bd40: a looping sound some animations start (George's sprite 0x55,
// animations 47 and 48: sounds 0x15 and 0x16).
SoundHandle PlayAnimationSound(u16 resource, s8 animation);
void PauseSound();   // 0x08065204: pause every sound effect channel
void SoundDriverStop();   // 0x0806534e: the FIFO DMA off
void SoundDriverStart();  // 0x080652d8
void ResumeSound();  // 0x08065228: resume them
// The music player (0x0300213c).
struct MusicPlayer {
    bool IsPlaying() const { return playing != 0; }  // 0x080697fc
    u32 CurrentSong() const { return song; }         // 0x080697f8
    void SetEffectPitch(SoundHandle h, s16 v);       // 0x08060b04 (inferred)
    void Stop();                                     // 0x08069800
    u8  unknown_00[4];
    u8  playing;      // +0x04
    u8  pad_05[3];
    u32 song;         // +0x08
    u8  masterFading; // +0x0c fade the master volume towards targetMaster
    u8  targetMaster; // +0x0d
    u8  fading;       // +0x0e set to fade towards targetVolume; the VBlank side clears it when there
    u8  targetVolume; // +0x0f
    u8  enabled;      // +0x10
};
extern MusicPlayer* gMusicPlayer;
// Step the master and music volume fades one unit, and let the driver play
// (the sound timer's handler; also inlined in SideScrollingScreen::Restart).
void StepVolumeFades();
void StartSong(u32 song);         // 0x08065380 on the sound driver
void SetMusicVolume(u8 volume);   // 0x0806513a
u8   MusicVolumeSetting();        // 0x0800b58c: the byte at 0x03002048
// 0x0800b54c: store the music volume setting and set the music to it (if it
// is at most MaxMusicVolume); returns the driver's volume from before.
u8   ApplyMusicVolume(u8 setting);
bool MusicFadeRunning();          // 0x08065416 on the sound driver: a song is loaded
void CancelMusicFadeNow();        // 0x080653ec: stop and free the song
// 0x0800b680: the song for a level (none for some), started at volume 50.
void PlayLevelMusic(u8 level);
// 0x0800bd74, each frame of a level: a random jungle sound every 10-20
// seconds (0x0800be30), and the sound cooldowns (0x0800bdf0).
void UpdateAmbientSounds();
void TickSoundCooldowns();
void PlayAmbientSound();
// The music controller (0x60 bytes, vtable 0x020006f8, at 0x02000760): an
// update-list object that changes songs. Playing a song fades the old one out
// to fadeTo, starts the new one at volume, then pauses itself until asked again.
//   IdleState               pause (nothing to do)
//   FadingDownOldSongState  wait for the music player's fade to end
//   CreateNewSongState      start the song (or, when stopping, end the fade)
class MusicController : public EngineListObject {
 public:
    MusicController();                                    // 0x0800aa4c
    ~MusicController() override {}                        // 0x0800aad4
    void Update() override { sm_.Update(this); }          // 0x0800b174
    const char* GetStateName() const override { return sm_.name(); }  // 0x0800b548
    void PlaySong(u32 song, u8 volume, u8 fadeTo);        // 0x0800ab00
    void StopMusic(u8 fadeTo);                            // 0x0800aee0

 private:
    void FadingDownOldSongState_Enter();   // 0x0800b1d8
    void FadingDownOldSongState_Update();  // 0x0800b1f0
    void FadingDownOldSongState_Exit();    // 0x0800b334
    void CreateNewSongState_Enter() {}     // 0x0800b360
    void CreateNewSongState_Update();      // 0x0800b364
    void CreateNewSongState_Exit() {}      // 0x0800b528
    void IdleState_Enter() { Pause(); }    // 0x0800b52c
    void IdleState_Update() {}             // 0x0800b540
    void IdleState_Exit() {}               // 0x0800b544
    void EndFadeNow();

    using SM = StateMachine<MusicController>;
    static const SM::State kFadingDownOldSongState;
    static const SM::State kCreateNewSongState;
    static const SM::State kIdleState;

    u32 unknown_1c_;      // +0x1c never touched
    SM  sm_;              // +0x20
    u8  stopping_ = 0;    // +0x54
    u8  volume_ = 0;      // +0x55 for the new song
    u8  fadeTo_ = 0;      // +0x56 volume the old song fades to (0: cut it at the end)
    u32 song_ = 0;        // +0x58
};
extern MusicController* gMusicController;
// 0x0800b958: one of two short UI sounds (0x2f, or 0x30 when alt is set).
inline void PlayKeySound(bool alt) { PlaySound(alt ? 0x30 : 0x2f, -1); }

// Squared length of a 24.8 vector, in 24.8 (0x0806958c).
Fixed LengthSquared(const Entity::Position& v);

// PlacedAmbientSound (0x0801f810..0x0802019c, 0x80 bytes): a looping sound that
// plays, repeatedly, while the player is within a radius of it. Its volume falls
// off linearly with the squared distance.
//   kMsgStop          mute: radius set to 0
//   destroy messages  stop the sound and destroy the object
//   anything else     restore the radius from the level data
struct PlacedAmbientSoundDef : PlacedObjectDef {
    Fixed interval;  // +0x14 seconds between plays, 24.8
    Fixed jitter;    // +0x18 random +- seconds on each interval, 24.8
    s32   radius;    // +0x1c pixels
    u32   sound;     // +0x20 sound id
};

class PlacedAmbientSound : public Entity {
 public:
    GAME_PLACED_CLASS(PlacedAmbientSound)
    static Entity* Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x0801f810
    PlacedAmbientSound(u16 type, const PlacedObjectDef* def);                       // 0x0801f82c
    ~PlacedAmbientSound() override;                                                 // 0x0801f960
    void Update() override { sm_.Update(this); }                                    // 0x0801f9a0
    const char* GetStateName() const override { return sm_.name(); }                // 0x08020198
    void HandleMessage(Entity* sender, u32 msg) override;                           // 0x0801fa04

 private:
    void SetRadius(s32 pixels);
    bool PlayerInRadius(Fixed* distanceSq) const;
    u8   VolumeAt(Fixed distanceSq) const;
    u32  NextInterval() { return u32(Random::Instance()->Jitter(interval_, jitter_)); }

    void UpdateSoundVolumeState_Enter() {}     // 0x0801fa6c
    void UpdateSoundVolumeState_Update();      // 0x0801fa70
    void UpdateSoundVolumeState_Exit() { StopSound(&sound_); }  // 0x0801fe04
    void PlayerOutOfRadiusState_Enter() {}     // 0x0801fe10
    void PlayerOutOfRadiusState_Update();      // 0x0801fe14
    void PlayerOutOfRadiusState_Exit() {}      // 0x0801fffc

    using SM = StateMachine<PlacedAmbientSound>;
    static const SM::State kUpdateSoundVolumeState;
    static const SM::State kPlayerOutOfRadiusState;

    SM sm_;                              // +0x2c
    SoundHandle sound_ = nullptr;        // +0x60
    const PlacedAmbientSoundDef* def_;   // +0x64
    Fixed radius_ = 0;                   // +0x68
    Fixed radiusSq_ = 0;                 // +0x6c
    Countdown untilNextPlay_;            // +0x70
    s32 interval_ = 0;                   // +0x78 frames
    s32 jitter_ = 0;                     // +0x7c frames
};

}  // namespace game
