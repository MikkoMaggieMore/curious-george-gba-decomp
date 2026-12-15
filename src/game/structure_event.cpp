// StructureEvent: hand-converted from the machine C++ in
// src/decomp/game/StructureEvent.cpp.
#include "game/game_flow.hpp"
#include "game/structure_event.hpp"
#include "game/display.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"

namespace game {

const char* const StructureEvent::kTypeName = "StructureEvent";

Entity* StructureEvent::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<StructureEvent, 0x34>())) StructureEvent(type, def);
}

StructureEvent::StructureEvent(u16 type, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20),
      def_(static_cast<const StructureEventDef*>(def)) {
    Pause();
}

void StructureEvent::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStart) enabled_ = true;
    else if (msg == kMsgStop) enabled_ = false;
    else if (enabled_ && Run()) SendMessageToTargets(&def_->onDone, this, msg);
}

namespace {
template <class Fn> void EachGameMode(Fn fn) {
    gGameModes->ForEach([&](void* m) { fn(static_cast<GameMode*>(m)); });
}

// Waits until the VBlank side has taken the music player's hold request.
void WaitForMusicHold() {
    while (gMusicPlayer->fading) WaitForVBlank();
}
}  // namespace

bool StructureEvent::Run() {
    switch (def_->command) {
        case 0: {
            const u16 arg = def_->arg2;
            EachGameMode([&](GameMode* m) { m->Command0(arg); });
            return true;
        }
        case 1:
            gGameFlow->set_level(Save()->currentLevel());
            EachGameMode([](GameMode* m) { m->StartLevel(); });
            return true;
        case 2:
            if (!Save()->HasStoredSave()) return false;
            Save()->set_flagAB(false);
            gGameFlow->set_level(Save()->currentLevel());
            return true;
        case 3: {
            // Hold the music while the save is written, then make sure the
            // right song is playing again.
            MusicPlayer* music = gMusicPlayer;
            const u32 song = music->song;
            music->fading = 1;
            music->targetVolume = 0;
            WaitForMusicHold();
            const bool ok = Save()->WriteToStorage();
            if (music->enabled && (!music->IsPlaying() || music->CurrentSong() != song)) {
                if (music->IsPlaying()) music->Stop();
                music->playing = 1;
                music->song = song;
                StartSong(song);
            }
            music->fading = 0;
            music->targetVolume = 0;
            SetMusicVolume(0);
            const u8 volume = MusicVolumeSetting();
            music->fading = 1;
            music->targetVolume = volume;
            return ok;
        }
        case 4:
            gMusicController->StopMusic(0);
            WaitForMusicHold();
            return Save()->LoadFromStorage();
        case 6:
            EachGameMode([](GameMode* m) { m->OpenPauseMenu(); });
            return true;
        case 7:
            EachGameMode([](GameMode* m) { m->Command7(); });
            return true;
        case 8:
            EachGameMode([](GameMode* m) { m->Command8(); });
            return true;
        case 12:
            Save()->ToggleFlagA8();
            return true;
        case 18: {
            Save()->set_flagAB(false);
            const u32 arg = def_->arg;
            EachGameMode([&](GameMode* m) { m->Command18(arg); });
            return true;
        }
        case 19: {
            const u32 c = def_->arg;
            gScreenFader->FadeToColour(10, MakeRgb15(c & 0x1f, (c >> 5) & 0x1f, (c >> 10) & 0x1f));
            gScreenFader->WaitForFade();
            gScreenFader->FadeToNormal(10);
            gScreenFader->WaitForFade();
            return true;
        }
        case 20:
            EachGameMode([](GameMode* m) { m->Command20(); });
            return true;
        case 21:
            gLevel->DetachGroup(1);
            return true;
        case 22:
            EachGameMode([](GameMode* m) { m->Command22(); });
            return true;
        case 23:
            EachGameMode([](GameMode* m) { m->Command23(); });
            return true;
        case 24:
            EachGameMode([](GameMode* m) { m->Command24(); });
            return true;
        case 25:
            Save()->set_flagAB(true);
            gGameFlow->set_level(u8(def_->arg));
            EachGameMode([](GameMode* m) { m->StartLevel(); });
            return true;
        case 26:
            Save()->ToggleFlagA7();
            return true;
        case 27: {
            const u8 layer = u8(def_->arg);
            if (IsLayerEnabled(layer)) DisableLayer(layer);
            else EnableLayer(layer);
            return false;
        }
        default:  // 5, 9-11, 13-17, 28
            return false;
    }
}

}  // namespace game
