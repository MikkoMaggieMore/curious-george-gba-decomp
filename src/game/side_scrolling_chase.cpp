// The chase sequences, hand-converted from the ROM.
#include "game/side_scrolling_chase.hpp"
#include "game/side_scrolling_player.hpp"
#include "game/world.hpp"

namespace game {

const char* const SideScrollingBackgroundChaseable::kTypeName = "SideScrollingBackgroundChaseable";

namespace {
// The HUD sprites here share this setup (layer 0, flag bit 5, OAM control
// "stopped" cleared).
void SetUpHudSprite(Sprite* s, u8 priority) {
    s->oam()->layerIndex = 0;
    s->oam()->layer = 0;
    s->oam()->flags |= 0x20;  // meaning not recovered
    s->oam()->priority = priority;
    s->oam()->control &= ~Sprite::kStopped;
}

// Where the HUD track is, and how far along the level each runner goes.
constexpr Fixed kTrackLeft = ToFixed(8), kTrackRight = ToFixed(232), kTrackY = ToFixed(140);
constexpr Fixed kChaseStart = ToFixed(32);
constexpr Fixed kChaseableEnd = 0xbea00;  // 3050 pixels
constexpr Fixed kPlayerEnd = 0x1fc400;    // 8132 pixels
}  // namespace

// ------------------------------------------------------------------ ChaseIcon

ChaseIcon::ChaseIcon(u16 resource, Fixed fromX, Fixed fromY, Fixed toX, Fixed toY,
                     EngineListObject* target, Fixed trackStart, Fixed trackEnd)
    : EngineListObject(0x80), fromX_(fromX), fromY_(fromY), toX_(toX), toY_(toY), target_(target),
      trackStart_(trackStart), trackEnd_(trackEnd) {
    sprite_ = Sprite::Create(resource, fromX, fromY);
    SetUpHudSprite(sprite_, 0);
}

void ChaseIcon::Update() {
    if (target_ == nullptr || target_->IsDead()) {
        Kill();
        return;
    }
    Entity::Position pos;
    target_->vf0B(&pos);

    Entity::Position offset = {toX_ - fromX_, toY_ - fromY_};
    const Fixed length = VectorLength(&offset);
    // How far along, 24.8 (0x100 = the whole track).
    const s32 t = ((pos.x - trackStart_) << 4) / ((trackEnd_ - trackStart_) >> 4);
    offset.x = s32((static_cast<long long>(offset.x) * t) >> 8);
    offset.y = s32((static_cast<long long>(offset.y) * t) >> 8);
    if (VectorLengthSquared(&offset) > s32((static_cast<long long>(length) * length) >> 8)) {
        // Past the end: stop at it.
        NormalizeVector(&offset);
        offset.x = s32((static_cast<long long>(offset.x) * length) >> 8);
        offset.y = s32((static_cast<long long>(offset.y) * length) >> 8);
        reached_ = 1;
    }
    sprite_->SetFixedPosition(fromX_ + offset.x, fromY_ + offset.y);
}

// ------------------------------------------------------------ SideScrollingBackgroundChaseable

using Chaseable = SideScrollingBackgroundChaseable;
const Chaseable::SM::State Chaseable::kIdleState = {
    &Chaseable::IdleState_Enter, &Chaseable::IdleState_Update, &Chaseable::IdleState_Exit, "IdleState"};
const Chaseable::SM::State Chaseable::kStoppedState = {
    &Chaseable::StoppedState_Enter, &Chaseable::StoppedState_Update, &Chaseable::StoppedState_Exit,
    "StoppedState"};

Entity* Chaseable::Create(u32 x, u32 y, u32, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<Chaseable, 0x120>())) Chaseable(Fixed(x), Fixed(y), savedState, type, def);
}

// Always on layer 2 (the background), whatever the level data says.
Chaseable::SideScrollingBackgroundChaseable(Fixed x, Fixed y, u32 savedState, u16 type,
                                            const PlacedObjectDef* def)
    : SideScrollingCreature(0, def->sprite, x, y, 2, savedState, 0, 0, type) {
    sm_.Start(this, kIdleState);
    flags_9b_ &= ~1;  // no gravity
    body_->flags &= ~(Body::kHitsBodies | Body::kSolid);
    body_->flags |= Body::kGhost;
    onCaught_ = static_cast<const ChaseableDef*>(def)->onCaught;

    u16 iconResource = 0;
    if (def->sprite == 1) {
        iconResource = 0x29;
    } else if (def->sprite == 2) {
        iconResource = 0x2b;
        sprite_->oam()->layerIndex = 3;
        sprite_->oam()->layer = 3;
    }
    icon_ = new (PoolAlloc(SizedFor<ChaseIcon, 0x48>())) ChaseIcon(iconResource, kTrackLeft, kTrackY, kTrackRight, kTrackY, this,
                                            kChaseStart, kChaseableEnd);
    playerIcon_ = new (PoolAlloc(SizedFor<ChaseIcon, 0x48>())) ChaseIcon(0x2a, kTrackLeft, kTrackY, kTrackRight, kTrackY,
                                                  gPlayerInterface->Self(), kChaseStart, kPlayerEnd);
    track_ = Sprite::Create(0x2c, 0, kTrackY);
    SetUpHudSprite(track_, 1);
}

Chaseable::~SideScrollingBackgroundChaseable() {
    if (track_) track_->Release();
    icon_->Kill();
    playerIcon_->Kill();
}

void Chaseable::StepPhysics() {
    // HUD mode 4 ends the chase. (The update below still runs this frame.)
    if (Save()->field90() == 4) Destroy();
    sm_.Update(this);
    SideScrollingCreature::StepPhysics();
}

void Chaseable::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgChaseStop) sm_.Change(this, kStoppedState);
}

void Chaseable::IdleState_Update() {
    body_->vx = kRunSpeed;
    if (icon_ && icon_->reached()) {
        SendMessageToTargets(&onCaught_, this, kMsgTrigger);
        gPlayer->Hurt(0x6400);  // all 100 hit points
        sm_.Change(this, kStoppedState);
    }
}

}  // namespace game
