// SideScrollingCuriousObject, hand-converted from the ROM.
#include "game/side_scrolling_curious.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"

namespace game {

const char* const SideScrollingCuriousObject::kTypeName = "SideScrollingCuriousObject";

using Curious = SideScrollingCuriousObject;
const Curious::SM::State Curious::kIdleState = {
    &Curious::IdleState_Enter, &Curious::IdleState_Update, &Curious::IdleState_Exit, "IdleState"};
const Curious::SM::State Curious::kBreakingState = {
    &Curious::BreakingState_Enter, &Curious::BreakingState_Update, &Curious::BreakingState_Exit,
    "BreakingState"};
const Curious::SM::State Curious::kDestroyedState = {
    &Curious::DestroyedState_Enter, &Curious::DestroyedState_Update, &Curious::DestroyedState_Exit,
    "DestroyedState"};

Entity* Curious::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Curious, 0x114>())) Curious(Fixed(x), Fixed(y), u8(layer), reinterpret_cast<u32*>(savedState),
                                          type, def);
}

Curious::SideScrollingCuriousObject(Fixed x, Fixed y, u8 layer, u32* savedState, u16 type,
                                    const PlacedObjectDef* def)
    : SideScrollingCreature(2, def->sprite, x, y, layer, u32(reinterpret_cast<uintptr_t>(savedState)),
                            s32(*savedState), 0, type),
      def_(static_cast<const CuriousObjectDef*>(def)) {
    if (def_->flipped) sprite_->oam()->flags |= Sprite::kFlipped;
    if (health_.hp != 0) {
        flags_9b_ |= 2;  // can be hurt
        sm_.Start(this, kIdleState);
    } else {
        flags_9b_ &= ~2;
        sm_.Start(this, kDestroyedState);
    }
    flags_9b_ &= ~1;  // no gravity
}

void Curious::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgDestroyA) {
        sm_.Change(this, kBreakingState);
        ZeroHealth();  // (BreakingState_Enter already did)
    } else if (msg == kMsgDestroyB) {
        Destroy();
    }
}

void Curious::OnTouch(HitBox* mine, SideScrollingCreature* other, HitBox* theirs) {
    if (other == gPlayerInterface->Self()) gPlayer->NoteCuriousObject();
    SideScrollingCreature::OnTouch(mine, other, theirs);
}

void Curious::StepPhysics() {
    body_->vx = 0;
    body_->vy = 0;
    sm_.Update(this);
    // When the marker's "pop" animation ends it leaves the pickup.
    if (marker_ && marker_->Animation() == 1 && (marker_->oam()->flags & Sprite::kFinished)) {
        if (Save()->field90() != 4)
            SpawnPickup(marker_->x() + ToFixed(18), marker_->y() + ToFixed(18), 0, u8(def_->pickup), false);
        marker_->Release();
        marker_ = nullptr;
    }
    SideScrollingCreature::StepPhysics();
}

// Sprites 17 and 18 make sounds on some frames.
void Curious::OnFrameEvent(const SpritePoint* ev) {
    const u16 sprite = def_->sprite;
    switch (ev->type) {
    case 20:
        if (sprite == 17) PlayObjectSound(13);
        else if (sprite == 18) PlayObjectSound(17);
        break;
    case 21:
        if (sprite == 17) PlayObjectSound(14);
        else if (sprite == 18) PlayObjectSound(17);
        break;
    case 22:
        if (sprite == 17) PlayObjectSound(15);
        else if (sprite == 18) PlayObjectSound(18);
        break;
    }
    SideScrollingCreature::OnFrameEvent(ev);
}

void Curious::IdleState_Enter() {
    sprite_->SetAnimation(2);
    if (marker_ == nullptr) {
        marker_ = Sprite::Create(0x1d, sprite_->x(), sprite_->y() - ToFixed(64), true);
        marker_->SetHidden(false);
        marker_->oam()->priority = u8(sprite_->oam()->priority - 1);
        marker_->oam()->layer = sprite_->oam()->layer;
        marker_->SetAnimation(0);
    }
}

void Curious::BreakingState_Enter() {
    sprite_->SetAnimation(3);
    ZeroHealth();
    // The break sound of each sprite (4..19; 8, 12 and 13 have none).
    static const s8 kBreakSound[16] = {4, 10, 8, 3, -1, 11, 2, 9, -1, -1, 5, 1, 7, 12, 16, 6};
    const u32 i = u32(def_->sprite) - 4;
    if (i < 16 && kBreakSound[i] >= 0) PlayObjectSound(u8(kBreakSound[i]));
    if (marker_) marker_->SetAnimation(1);
}

void Curious::BreakingState_Update() {
    if (!(sprite_->oam()->flags & Sprite::kFinished)) return;
    SendMessageToTargets(&def_->onBroken, this, kMsgTrigger);
    sm_.Change(this, kDestroyedState);
}

}  // namespace game
