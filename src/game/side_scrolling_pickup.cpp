// SideScrollingPickup, hand-converted from the ROM.
#include "game/play_screen.hpp"
#include "game/side_scrolling_pickup.hpp"
#include "game/display.hpp"
#include "game/physics.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"

namespace game {

const char* const SideScrollingPickup::kTypeName = "SideScrollingPickup";

using Pickup = SideScrollingPickup;
const Pickup::SM::State Pickup::kIdleState = {
    &Pickup::IdleState_Enter, &Pickup::IdleState_Update, &Pickup::IdleState_Exit, "Idle"};
const Pickup::SM::State Pickup::kKillState = {
    &Pickup::KillState_Enter, &Pickup::KillState_Update, &Pickup::KillState_Exit, "Kill"};
const Pickup::SM::State Pickup::kPickedUpState = {
    &Pickup::PickedUpState_Enter, &Pickup::PickedUpState_Update, &Pickup::PickedUpState_Exit, "PickedUp"};
const Pickup::SM::State Pickup::kFlyingToHUDState = {
    &Pickup::FlyingToHUDState_Enter, &Pickup::FlyingToHUDState_Update, &Pickup::FlyingToHUDState_Exit,
    "FlyingToHUD"};
const Pickup::SM::State Pickup::kActiveState = {
    &Pickup::ActiveState_Enter, &Pickup::ActiveState_Update, &Pickup::ActiveState_Exit, "Active"};

// A static constructor (0x08030ec0) sets these.
s32 Pickup::sClock = 0;
s32 Pickup::sClockStep = 0x19;

namespace {

// Pickup template ids by kind (0x0806cd20).
const u32 kTemplateIds[9] = {0x71, 0x6e, 0x6f, 0x6d, 0x72, 0x72, 0x73, 0x70, 0x74};

// Where on screen (24.8) each kind flies to: its HUD counter.
constexpr Fixed kHudHealthX = 0x7800;  // 120 px
constexpr Fixed kHudBananaX = 0x5000;  // 80 px
constexpr Fixed kHudRightX = 0xb400;   // 180 px
constexpr Fixed kHudY = 0x1000;        // 16 px

// A timer pickup further than this (squared, 24.8: 200 px) from George goes.
constexpr Fixed kTimerRangeSq = 0x9c4000;

constexpr u32 kBananasPerLife = 50;

template <class Fn> void NotifyObservers(Fn fn) {
    gPlayerInterface->observers().ForEach([&](void* o) { fn(static_cast<PlayerObserver*>(o)); });
}

}  // namespace

Entity* SpawnPickup(Fixed x, Fixed y, u8 layer, u8 kind, bool collectNow) {
    const auto* t = static_cast<const PickupTemplate*>(FindLevelData(kTemplateIds[kind]));
    auto* p = new (PoolAlloc(SizedFor<Pickup, 0x94>())) Pickup(x, y, layer, t);
    if (collectNow) p->Collect();
    return p;
}

Entity* Pickup::Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Pickup, 0x94>())) Pickup(Fixed(x), Fixed(y), u8(layer), savedState, type,
                                        static_cast<const PickupDef*>(def));
}

Pickup::SideScrollingPickup(Fixed x, Fixed y, u8 layer, u32 savedState, u16 type, const PickupDef* def)
    : SideScrollingObject(def->sprite, x, y, layer, savedState, type),
      kind_(def->kind),
      value_(def->value),
      soundVariant_(def->soundVariant),
      speed_(def->speed) {
    flags_74_ = u8((def->removeAfter & 1) | (def->flyToHud & 1) << 1 | (def->keepInMode2 & 1) << 2 |
                   (def->keepInMode4 & 1) << 3);
    Init();
}

Pickup::SideScrollingPickup(Fixed x, Fixed y, u8 layer, const PickupTemplate* t)
    : SideScrollingObject(t->sprite, x, y, layer, 0, 0xffff),
      kind_(t->kind),
      value_(t->value),
      soundVariant_(t->soundVariant),
      speed_(t->speed) {
    flags_74_ = u8((t->removeAfter & 1) | (t->flyToHud & 1) << 1 | (t->keepInMode2 & 1) << 2 |
                   (t->keepInMode4 & 1) << 3 | kSpawned);
    Init();
}

void Pickup::Init() {
    ReadBox();
    sprite_->SetHidden(true);  // Idle shows it (unless it goes at once)
    sm_.Start(this, kIdleState);
}

void Pickup::ReadBox() {
    const SpriteFrame& f = sprite_->CurrentFrame();
    const SpriteBox* box = f.boxes();
    for (u8 n = f.boxCount(); n != 0; --n, ++box) {
        if (box->type == 4) {
            boxX_ = box->x;
            boxY_ = box->y;
            boxW_ = box->width;
            boxH_ = box->height;
        }
    }
}

void Pickup::AddHitBox() {
    HitBox* b = gCollision->NewBox();
    b->left = s16(boxX_ + (sprite_->x() >> 8));
    b->right = s16(b->left + boxW_);
    b->top = s16(boxY_ + (sprite_->y() >> 8));
    b->bottom = s16(b->top + boxH_);
    gCollision->Commit(this, 4, CollisionManager::kPlatformTag);
}

void Pickup::Update() {
    sm_.Update(this);
    if (!IsDead() && !(flags_74_ & kCollecting)) AddHitBox();
    if (kind_ == kPickupBanana && !(flags_74_ & kCollecting)) {
        // Every banana shows the same frame.
        sprite_->SetFrame(u8(u32(sClock >> 8) % sprite_->FrameCount()));
    } else if (kind_ == kPickupTimer && !sm_.Is(kFlyingToHUDState)) {
        Sprite* player = gPlayer->sprite();
        Position d = {sprite_->x() - player->x(), sprite_->y() - player->y()};
        if (VectorLengthSquared(&d) > kTimerRangeSq) Vanish();
    }
}

void Pickup::HandleMessage(Entity*, u32 msg) {
    if ((msg == kMsgDestroyA || msg == kMsgDestroyB) && !sm_.Is(kFlyingToHUDState)) Vanish();
}

void Pickup::OnTouch(HitBox*, SideScrollingCreature* other, HitBox* theirs) {
    if (other == gPlayerInterface->Self() && theirs->type() == 0 && sm_.Is(kIdleState)) {
        if (gPlayerInterface->CanCollect(u8(kind_))) {
            Collect();
            flags_ |= 2;  // (bit 1 of the entity flags; meaning not recovered)
        } else if (kind_ == kPickupHealth) {
            // Health is full: the health gauge reacts instead.
            NotifyObservers([](PlayerObserver* o) { o->OnEvent13(); });
        }
    } else if ((kind_ == kPickupScore7 || kind_ == kPickupItem8) && sm_.Is(kIdleState) &&
               gPlayerInterface->CanCollect(u8(kind_))) {
        // These two are also collected by whatever else touches them, which goes.
        Collect();
        flags_ |= 2;
        other->Destroy();
    }
}

void Pickup::Collect() {
    sm_.Change(this, (flags_74_ & kFlyToHud) ? kFlyingToHUDState : kPickedUpState);
}

// ------------------------------------------------------------------ Idle

void Pickup::IdleState_Enter() {
    if (kind_ == kPickupLife) {
        // A placed extra life is only there until it is collected.
        if (!(flags_74_ & kSpawned) && gSession->screen->Collected(type_)) {
            Vanish();
            return;
        }
    } else if (kind_ == kPickupTimer) {
        // Only in levels played before (inferred: the timed replay).
        SaveData* save = Save();
        if (save->LevelState(save->currentLevel()) <= 1) {
            Vanish();
            return;
        }
    }
    sprite_->SetAnimation(3);
    sprite_->oam()->control &= ~Sprite::kStopped;
    sprite_->SetHidden(false);
}

void Pickup::IdleState_Update() {
    if (kind_ == kPickupScore7 || kind_ == kPickupItem8) {
        // Drift left at 0-2 px a frame (rerolled while 0) and go off screen.
        if (drift_ == 0) drift_ = (Random::Instance()->Range(0, 3) + 1) >> 1;
        sprite_->SetFixedX(sprite_->x() - drift_ * 0x100);
        if (sprite_->x() < 0) Destroy();  // (it carries on below, as in the ROM)
    }
    const u8 mode = Save()->field90();
    if (mode == 2) {
        if (!(flags_74_ & kKeepInMode2)) Vanish();
    } else if (mode == 4 && !(flags_74_ & kKeepInMode4)) {
        Vanish();
    }
}

// ------------------------------------------------------------------ PickedUp

void Pickup::PickedUpState_Enter() {
    flags_74_ |= kCollecting;
    SaveData* save = Save();
    switch (kind_) {
    case kPickupHealth:
        gPlayerInterface->AddHealth(value_ << 8);
        break;
    case kPickupBanana:
        save->set_score(u32(save->score() + value_));
        if (save->score() >= s32(kBananasPerLife)) {
            if (gPlayerInterface->CanCollect(kPickupLife)) {
                save->set_score(u32(save->score()) - kBananasPerLife);
                SpawnPickup(sprite_->x(), sprite_->y(), 0, kPickupLife, true);
            } else {
                // No room for another life: this banana does not count.
                save->set_score(u32(save->score() - value_));
            }
        }
        break;
    case kPickupKind2:
        gPlayer->field124_ += 10;
        break;
    case kPickupLife:
        if (save->lives() < 99) save->set_lives(u8(save->lives() + 1));
        if (!(flags_74_ & kSpawned)) gSession->screen->AddCollected(type_);
        break;
    case kPickupTimer:
        save->set_field90(4);
        save->StartTimer();
        break;
    case kPickupItem6:
    case kPickupItem8:
        if (save->clockRunning()) save->set_clockRunning(false);
        break;
    case kPickupScore7:
        save->set_score(u32(save->score() + value_));
        break;
    default:
        break;
    }
    sprite_->SetAnimation(2);
}

// Hold the sprite at a point of the screen.
void Pickup::PinToScreen(Fixed sx, Fixed sy) {
    const BackgroundLayer* bg = gDisplay->map.layers[sprite_->oam()->layerIndex];
    sprite_->SetFixedPosition(bg->ScrollX() + sx, bg->ScrollY() + sy);
}

void Pickup::PickedUpState_Update() {
    if (ShowsInHud()) {
        PinToScreen(kHudRightX, kHudY);
        // A newer item took the HUD spot: start over (inferred).
        if (Save()->clockRunning()) {
            sprite_->ResetFrame();
            Save()->set_clockRunning(false);
        }
    }
    if (sprite_->oam()->flags & Sprite::kFinished) {
        if (!(flags_74_ & kRemoveAfter)) {
            sm_.Change(this, kActiveState);
        } else {
            if (ShowsInHud()) Save()->set_clockRunning(true);
            Kill();  // (without the destroyed flag)
        }
    }
}

// ------------------------------------------------------------------ FlyingToHUD

void Pickup::FlyingToHUDState_Enter() {
    sprite_->SetAnimation(1);
    SpriteOam* oam = sprite_->oam();
    oam->layer = 0;
    oam->priority = 0;
    PlayPickupSound(oam->resource, soundVariant_);
    switch (kind_) {
    case kPickupHealth:
        NotifyObservers([](PlayerObserver* o) { o->OnEvent13(); });
        hudX_ = kHudHealthX;
        hudY_ = kHudY;
        break;
    case kPickupBanana:
    case kPickupKind2:
        NotifyObservers([](PlayerObserver* o) { o->OnEvent14(); });
        hudX_ = kHudBananaX;
        hudY_ = kHudY;
        break;
    case kPickupLife:
        NotifyObservers([](PlayerObserver* o) { o->OnEvent15(); });
        hudX_ = kHudRightX;
        hudY_ = kHudY;
        break;
    case kPickupTimer:
        NotifyObservers([](PlayerObserver* o) { o->OnEvent16(); });
        hudX_ = kHudRightX;
        hudY_ = kHudY;
        break;
    case kPickupItem6:
        hudX_ = kHudRightX;
        hudY_ = kHudY;
        break;
    default:  // 5, 7 and 8 keep (0, 0)
        break;
    }
}

void Pickup::FlyingToHUDState_Update() {
    const BackgroundLayer* bg = gDisplay->map.layers[sprite_->oam()->layerIndex];
    const Fixed scrollX = bg->ScrollX();
    const Fixed scrollY = bg->ScrollY();
    if (ShowsInHud() && Save()->clockRunning()) Save()->set_clockRunning(false);
    Position d = {sprite_->x() - scrollX - hudX_, sprite_->y() - scrollY - hudY_};
    if (VectorLengthSquared(&d) < FixMul(speed_, speed_)) {
        sm_.Change(this, kPickedUpState);
    } else {
        NormalizeVector(&d);
        sprite_->SetFixedPosition(sprite_->x() - FixMul(d.x, speed_), sprite_->y() - FixMul(d.y, speed_));
    }
    gPlayerInterface->NotePickupBusy();
}

void Pickup::ActiveState_Update() {
    if (!(sprite_->oam()->flags & Sprite::kFinished)) gPlayerInterface->NotePickupBusy();
}

}  // namespace game
