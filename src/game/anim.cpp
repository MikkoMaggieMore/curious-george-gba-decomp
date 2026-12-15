// PalCycleAction and MultilayerMatrixAnim, hand-converted from the ROM.
#include "game/anim.hpp"
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------- PalCycleAction
const char* const PalCycleAction::kTypeName = "PalCycleAction";

Entity* PalCycleAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PalCycleAction, 0x34>())) PalCycleAction(type, def);
}

void PalCycleAction::HandleMessage(Entity*, u32) {
    const PalCycleActionDef* d = def<PalCycleActionDef>();
    Start(d->period, d->paletteRow, d->count);
}

void PalCycleAction::Start(u32 period, u32 row, u32 count) {
    EnsureTask();
    task_->Start(period, row, count);
}

void PalCycleAction::EnsureTask() {
    if (!task_) task_ = PaletteCycleTask::Allocate();
}

void PalCycleAction::ReleaseTask() {
    if (!task_) return;
    task_->Release();
    gTasks->objDirty = 0xffff;
    gTasks->bgDirty = 0xffff;
    task_ = nullptr;
}

// ---------------------------------------------------------------- MultilayerMatrixAnim
const char* const MultilayerMatrixAnim::kTypeName = "MultilayerMatrixAnim";

MultilayerMatrixAnim::MultilayerMatrixAnim(Fixed x, Fixed y, u16 type) : Entity(type, x, y, 0x20) {
    flags_ = kFlagActive;
}

MultilayerMatrixAnim::~MultilayerMatrixAnim() {
    for (Layer*& layer : layers_) {
        delete layer;
        layer = nullptr;
    }
}

bool MultilayerMatrixAnim::AddLayer(u32 index) {
    layers_[index] = new Layer;
    return true;
}

// ---------------------------------------------------------------- PlacedAnimation
const char* const PlacedAnimation::kTypeName = "PlacedAnimation";

const PlacedAnimation::SM::State PlacedAnimation::kPlayingSequenceState = {
    &PlacedAnimation::PlayingSequenceState_Enter, &PlacedAnimation::PlayingSequenceState_Update,
    &PlacedAnimation::PlayingSequenceState_Exit, "PlayingSequenceState"};

// Factory entry "PlacedAnimation" (table 0x0806a8a8).
Entity* PlacedAnimation::Create(u32 x, u32 y, u32, u32 savedState, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedAnimation, 0x7c>()))
        PlacedAnimation(Fixed(x), Fixed(y), type, reinterpret_cast<const State*>(savedState), def);
}

void PlacedAnimation::DefaultState(const PlacedObjectDef* def, State* out) {
    const auto* d = static_cast<const PlacedAnimationDef*>(def);
    out->playing = d->playing;
    out->restart = 1;
    out->flipped = 0;
    out->animation = d->initialAnimation;
    out->previous = 0;
}

PlacedAnimation::PlacedAnimation(Fixed x, Fixed y, u16 type, const State* saved, const PlacedObjectDef* def)
    : Entity(type, x, y, 0x20), def_(static_cast<const PlacedAnimationDef*>(def)) {
    gPersistentObjects->Register(this);

    u8 layer = def_->layer, priority = def_->layer;
    if (def_->layer == 0xff) {
        layer = def_->PlacedObjectDef::layer;
        if (const BackgroundLayer* bg = gDisplay->map.layers[layer]) priority = Display::Priority(bg);
    }
    state_ = *saved;
    sprite_ = Sprite::Create(def_->sprite, x, y, layer, priority, def_->sprite1d, def_->sprite1c ^ 1);

    SpriteOam* oam = sprite_->oam();
    oam->flags = def_->flag40 ? (oam->flags | Sprite::kFlag40) : (oam->flags & ~Sprite::kFlag40);
    if (!def_->visible) Hide();
    if (state_.flipped || def_->flipped) oam->flags |= Sprite::kFlipped;
}

PlacedAnimation::~PlacedAnimation() {
    gPersistentObjects->Unregister(this);
    if (sprite_) sprite_->Release();
}

void PlacedAnimation::Play(u8 animation) {
    state_.previous = state_.animation;
    state_.animation = animation;
    state_.restart = 1;
}

void PlacedAnimation::SetFlipped(bool flipped) {
    state_.flipped = flipped;
    SpriteOam* oam = sprite_->oam();
    oam->flags = (oam->flags & ~Sprite::kFlipped) | (flipped ? Sprite::kFlipped : 0);
}

void PlacedAnimation::Update() {
    sm_.Update(this);
    if (!def_->followLayerScroll) return;

    // Meant to record the layer's starting scroll once; the ROM tests the flag
    // the wrong way round, so this never runs and the first frame moves the
    // sprite by the layer's whole scroll.
    if (layerKnown_) {
        if (BackgroundLayer* bg = gDisplay->map.layers[def_->PlacedObjectDef::layer]) {
            layerX_ = bg->ScrollX();
            layerY_ = bg->ScrollY();
        }
        layerKnown_ = true;
    }
    BackgroundLayer* bg = gDisplay->map.layers[sprite_->oam()->layerIndex];
    const Fixed sx = bg->ScrollX(), sy = bg->ScrollY();
    sprite_->SetFixedPosition(sprite_->x() - (layerX_ - sx), sprite_->y());
    layerX_ = sx;
    layerY_ = sy;
}

void PlacedAnimation::HandleMessage(Entity*, u32 msg) {
    SpriteOam* oam = sprite_->oam();
    switch (msg) {
    case kMsgTrigger:
        break;
    case 0xfa6:
        Play(state_.previous);
        break;
    case 0xfa7:
        oam->flags |= Sprite::kFlag40;
        break;
    case 0xfa8:
        oam->flags &= ~Sprite::kFlag40;
        break;
    case kMsgHidden:
        sprite_->SetHidden(true);
        SendMessageToTargets(&def_->onHidden, this, kMsgTrigger);
        break;
    case kMsgShown:
        sprite_->SetHidden(false);
        if (def_->hideWhenDone) {
            state_.restart = 1;
            sprite_->Unhold();
        }
        SendMessageToTargets(&def_->onShown, this, kMsgTrigger);
        break;
    case 0xfb3:
        sprite_->Hold();
        Report(&def_->onHold);
        break;
    case 0xfb4:
        sprite_->Unhold();
        Report(&def_->onRelease);
        break;
    case 0xfb5:
        state_.playing = 0;
        oam->flags &= ~Sprite::kFinished;
        oam->control |= Sprite::kStopped;
        break;
    case 0xfb6:
        state_.playing = 1;
        oam->control &= ~Sprite::kStopped;
        break;
    case kMsgDestroyA:
    case kMsgDestroyB:
        Destroy();
        break;
    case 0xfc5:
        sprite_->SetFrame(0);
        Report(&def_->onRelease);
        break;
    case 0xfdd:
        sprite_->SetFrame(u8(Random::Instance()->Range(0, sprite_->FrameCount() - 1)));
        break;
    case 0xfe2:
        sprite_->SetFrame(u8(sprite_->FrameCount() - 1));
        break;
    case 0xfe3:
        SetFlipped(!state_.flipped);
        break;
    case 0xfe5:
        Play(u8(state_.animation + 1));
        break;
    default:
        Play(u8(msg));
        break;
    }
}

void PlacedAnimation::PlayingSequenceState_Enter() {
    sprite_->RestartAnimation(state_.animation);
    state_.restart = 0;
    SpriteOam* oam = sprite_->oam();
    if (!state_.playing) {
        oam->flags &= ~Sprite::kFinished;
        oam->control |= Sprite::kStopped;
    } else {
        oam->control &= ~Sprite::kStopped;
    }
    Report(&def_->onStart);
}

void PlacedAnimation::PlayingSequenceState_Update() {
    if (state_.restart) {
        sm_.Change(this, kPlayingSequenceState);
        return;
    }
    if (sprite_->oam()->flags & Sprite::kFinished) {
        if (def_->hideWhenDone) {
            Hide();
            sprite_->Hold();
        }
        SendMessageToTargets(&def_->onFinished, this, kMsgTrigger);
    }
}

}  // namespace game
