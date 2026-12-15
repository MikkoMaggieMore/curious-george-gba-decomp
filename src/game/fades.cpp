// Fade actions, hand-converted from the ROM.
#include "game/fades.hpp"
#include "game/side_scrolling_player.hpp"

namespace game {

// ---------------------------------------------------------------- FadeToNormalAction
const char* const FadeToNormalAction::kTypeName = "FadeToNormalAction";

Entity* FadeToNormalAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<FadeToNormalAction, 0x30>())) FadeToNormalAction(type, def);
}

void FadeToNormalAction::HandleMessage(Entity*, u32) {
    const FadeToNormalDef* d = def<FadeToNormalDef>();
    gScreenFader->FadeToNormal(d->frames);
    gScreenFader->WaitForFade();
    SendMessageToTargets(&d->targets, this, kMsgTrigger);
}

// ---------------------------------------------------------------- FadeToColourAction
const char* const FadeToColourAction::kTypeName = "FadeToColourAction";

Entity* FadeToColourAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<FadeToColourAction, 0x30>())) FadeToColourAction(type, def);
}

void FadeToColourAction::HandleMessage(Entity*, u32) {
    const FadeToColourDef* d = def<FadeToColourDef>();
    gScreenFader->FadeToColour(d->frames, MakeRgb15(d->red, d->green, d->blue));
    gScreenFader->WaitForFade();
    SendMessageToTargets(&d->targets, this, kMsgTrigger);
}

// ---------------------------------------------------------------- FadeAction
const char* const FadeAction::kTypeName = "FadeAction";

Entity* FadeAction::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<FadeAction, 0x38>())) FadeAction(type, def);
}

void FadeAction::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgStop) {
        ReleaseTask();
        return;
    }
    const FadeActionDef* d = def<FadeActionDef>();
    if (started_) {
        Reverse(d->frames);
        return;
    }
    // With fadeFrom the fade goes towards the palette of a sprite resource.
    const u32 colour = d->fadeFrom ? d->fromResource : MakeRgb15(d->red, d->green, d->blue);
    Start(d->frames, colour, Fixed(d->amount) << 8);
    notified_ = 0;
    started_ = 1;
}

void FadeAction::Update() {
    if (!task_) return;
    if (task_->finished() && !notified_) {
        SendMessageToTargets(&def<FadeActionDef>()->targets, this, kMsgTrigger);
        notified_ = 1;
    }
    task_->set_paused(gGamePaused != 0);
}

void FadeAction::Reverse(u32 frames) {
    if (task_) task_->Reverse(frames);
}

void FadeAction::Start(u32 frames, u32 colour, s32 to) {
    EnsureTask();
    if (!def<FadeActionDef>()->fadeFrom) {
        task_->FadeTo(Rgb15(colour), frames, 0, to, false, true);
    } else {
        task_->FadeFrom(colour, frames, 0, to, false, true);
    }
}

void FadeAction::EnsureTask() {
    if (!task_) task_ = PaletteFadeTask::Allocate();
}

void FadeAction::ReleaseTask() {
    if (!task_) return;
    task_->Release();
    task_ = nullptr;
}

// ---------------------------------------------------------------- PlacedAreaFade
const char* const PlacedAreaFade::kTypeName = "PlacedAreaFade";
u32 PlacedAreaFade::level_ = 0;

Entity* PlacedAreaFade::Create(u32, u32, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedAreaFade, 0x34>())) PlacedAreaFade(type, def);
}

PlacedAreaFade::PlacedAreaFade(u16 type, const PlacedObjectDef* def)
    : Entity(type, ToFixed(def->x), ToFixed(def->y), 0x20), def_(static_cast<const PlacedAreaFadeDef*>(def)) {}

void PlacedAreaFade::HandleMessage(Entity*, u32 msg) {
    if (IsDestroyMessage(msg)) Destroy();
}

void PlacedAreaFade::Update() {
    const Sprite* player = gPlayer->sprite();
    const Fixed px = player->x(), py = player->y();
    if (px > ToFixed(def_->x) && px < ToFixed(def_->x + def_->width) &&
        py > ToFixed(def_->y) && py < ToFixed(def_->y + def_->height)) {
        active_ = true;
        inside_ = true;
    }
    StepBlend();
    wasInside_ = inside_;
    inside_ = false;
}

void PlacedAreaFade::StepBlend() {
    if (!active_) return;
    fadingIn_ = inside_;
    if (!fadingIn_ && level_ != 0) {
        --level_;
        SetBlendAlpha(u8(level_), u8(16 - level_));
        if (level_ == 0) active_ = false;
    } else if (fadingIn_ && level_ < 16) {
        ++level_;
        SetBlendAlpha(u8(level_), u8(16 - level_));
    }
}

}  // namespace game
