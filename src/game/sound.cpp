// PlacedAmbientSound, hand-converted from the ROM (0x0801f810..0x0802019c).
#include "game/sound.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/world.hpp"

namespace game {

const char* const PlacedAmbientSound::kTypeName = "PlacedAmbientSound";

const PlacedAmbientSound::SM::State PlacedAmbientSound::kUpdateSoundVolumeState = {
    &PlacedAmbientSound::UpdateSoundVolumeState_Enter, &PlacedAmbientSound::UpdateSoundVolumeState_Update,
    &PlacedAmbientSound::UpdateSoundVolumeState_Exit, "UpdateSoundVolumeState"};
const PlacedAmbientSound::SM::State PlacedAmbientSound::kPlayerOutOfRadiusState = {
    &PlacedAmbientSound::PlayerOutOfRadiusState_Enter, &PlacedAmbientSound::PlayerOutOfRadiusState_Update,
    &PlacedAmbientSound::PlayerOutOfRadiusState_Exit, "PlayerOutOfRadiusState"};

// Factory entry "PlacedAmbientSound" (table 0x0806ab48).
Entity* PlacedAmbientSound::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedAmbientSound, 0x80>())) PlacedAmbientSound(type, def);
}

PlacedAmbientSound::PlacedAmbientSound(u16 type, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20),
      def_(static_cast<const PlacedAmbientSoundDef*>(def)) {
    untilNextPlay_.Set(0, 0, 0);
    gPersistentObjects->Register(this);
    flags_ |= kFlagActive;
    interval_ = def_->interval * s32(kFramesPerSecond) >> 8;
    jitter_ = def_->jitter * s32(kFramesPerSecond) >> 8;
    untilNextPlay_.remaining.SetFrames(NextInterval());
    SetRadius(def_->radius);
    sm_.Start(this, kPlayerOutOfRadiusState);
}

PlacedAmbientSound::~PlacedAmbientSound() {
    StopSound(&sound_);
    gPersistentObjects->Unregister(this);
}

SoundHandle PlayAnimationSound(u16 resource, s8 animation) {
    if (resource == 0x55) {
        if (animation == 47) return PlaySound(0x15, -1);
        if (animation == 48) return PlaySound(0x16, -1);
    }
    return nullptr;
}

void PlacedAmbientSound::SetRadius(s32 pixels) {
    radius_ = ToFixed(pixels);
    radiusSq_ = Fixed((s64(radius_) * radius_) >> 8);  // 64-bit multiply 0x08067ac4
}

void PlacedAmbientSound::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStop) {
        radius_ = 0;
        radiusSq_ = 0;
    } else if (IsDestroyMessage(msg)) {
        StopSound(&sound_);
        sound_ = nullptr;
        Destroy();
    } else {
        SetRadius(def_->radius);
    }
}

// Inside the square around the object first, then the circle.
bool PlacedAmbientSound::PlayerInRadius(Fixed* distanceSq) const {
    const Position player = gPlayerInterface->GetPosition();
    const Position self = GetPosition();
    const Position d = {player.x - self.x, player.y - self.y};
    if (!(d.x < radius_ && d.x > -radius_ && d.y < radius_ && d.y > -radius_)) return false;
    *distanceSq = LengthSquared(d);
    return *distanceSq < radiusSq_;
}

// Full volume at the object, silent at the edge.
u8 PlacedAmbientSound::VolumeAt(Fixed distanceSq) const {
    if (radiusSq_ == 0 || distanceSq > radiusSq_) return 0;
    const s32 ratio = (distanceSq << 4) / (radiusSq_ >> 4);  // 24.8
    const u8 max = MasterVolume();
    return u8(max - s32((s64(ratio) * (u32(max) << 8)) >> 16));
}

// 0x0801fa70: while the player is near, keep the sound's volume in step with
// the distance; when it has finished, wait out the interval and play it again.
void PlacedAmbientSound::UpdateSoundVolumeState_Update() {
    Fixed distanceSq = 0;
    if (!PlayerInRadius(&distanceSq)) {
        sm_.Change(this, kPlayerOutOfRadiusState);
        return;
    }
    if (IsSoundPlaying(sound_)) {
        SetSoundVolume(sound_, VolumeAt(distanceSq));
        return;
    }
    ClockTime& wait = untilNextPlay_.remaining;
    if (wait.TotalFrames() == 0) {
        sound_ = PlaySound(def_->sound, -1);
        SetSoundVolume(sound_, VolumeAt(distanceSq));
        wait.SetFrames(NextInterval());
        return;
    }
    wait.Tick();
}

// 0x0801fe14
void PlacedAmbientSound::PlayerOutOfRadiusState_Update() {
    Fixed distanceSq = 0;
    if (PlayerInRadius(&distanceSq)) sm_.Change(this, kUpdateSoundVolumeState);
}

}  // namespace game
