// The effect pool (0x0800c16c..0x0800c6ee): up to 32 fire-and-forget sprite
// effects. Hand-converted from the ROM.
#include "game/world_map.hpp"

namespace game {

EffectPool* gEffects;  // 0x03002064

// 0x08063e2c on the sprite manager's OAM table (0x02000004 +4): take a free
// OAM shadow entry for a sprite resource.
SpriteOam* AllocSpriteOam(u16 resource);

namespace {
// The OAM speed encoding: whole and fraction parts of |v|. Negative speeds
// store whole - 1 and 1 - fraction, as the ROM does, with the sign flag set.
void SetSpeedX(SpriteOam* oam, Fixed v) {
    s32 whole = v >> 8;
    if (whole < 0) whole = -whole;
    oam->speedX = u8(whole);
    oam->speedXFraction = u8(v);
    if (v < 0) {
        oam->flags |= Sprite::kSpeedXNegative;
        oam->speedX = u8(whole - 1);
        oam->speedXFraction = u8(1 - u8(v));
    }
}
void SetSpeedY(SpriteOam* oam, Fixed v) {
    s32 whole = v >> 8;
    if (whole < 0) whole = -whole;
    oam->speedY = u8(whole);
    oam->speedYFraction = u8(v);
    if (v < 0) {
        oam->flags |= Sprite::kSpeedYNegative;
        oam->speedY = u8(whole - 1);
        oam->speedYFraction = u8(1 - u8(v));
    }
}
}  // namespace

void EffectPool::Create() { gEffects = new EffectPool; }

void EffectPool::Destroy() {
    delete gEffects;
    gEffects = nullptr;
}

EffectPool::EffectPool() {
    count_ = 0;
    for (Slot& s : slots_) s.active = 0;
}

u32 EffectPool::Spawn(const EffectDesc& d) {
    if (count_ == 32) return 32;
    ++count_;
    u32 i = 0;
    while (slots_[i].active) ++i;

    SpriteOam* oam = AllocSpriteOam(u16(d.resource));
    oam->animation = u8(d.animation);
    oam->layer = u8(d.layer);
    oam->layerIndex = u8(d.layerIndex);
    oam->priority = u8(d.priority);
    oam->x = s16(d.x >> 8);
    oam->xFraction = u8(d.x);
    oam->y = s16(d.y >> 8);
    oam->yFraction = u8(d.y);
    SetSpeedX(oam, d.vx);
    SetSpeedY(oam, d.vy);
    if (d.flag40) oam->flags |= Sprite::kFlag40;
    if (d.flag20) oam->flags |= Sprite::kFlag20;

    Slot& s = slots_[i];
    s.oam = oam;
    s.lifetime = d.lifetime & 0x1fff;
    s.endWithAnimation = d.endWithAnimation & 1;
    s.gravity = d.gravity & 1;
    s.drag = d.drag;
    s.vx = d.vx;
    s.vy = d.vy;
    s.active = 1;
    return i;
}

void EffectPool::Update() {
    for (u32 i = 0; i < 32; ++i)
        if (slots_[i].active) Step(i);
}

void EffectPool::Step(u32 i) {
    Slot& s = slots_[i];
    if (s.lifetime != 0 && --s.lifetime == 0) {
        Free(i);
        return;
    }
    SpriteOam* oam = s.oam;
    if (s.endWithAnimation && (oam->flags & Sprite::kFinished)) {
        Free(i);
        return;
    }
    if (s.drag != 0x100) {
        s.vx = FixMul(s.vx, s.drag);
        s.vy = FixMul(s.vy, s.drag);
        SetSpeedX(oam, s.vx);
        SetSpeedY(oam, s.vy);
    }
    if (s.gravity) {
        // Add 0x3c to the y speed in the OAM entry directly (sign and magnitude).
        oam = s.oam;
        if (!(oam->flags & Sprite::kSpeedYNegative)) {
            const u8 f = oam->speedYFraction;
            if (u8(f + 0x3c) < f) ++oam->speedY;
            oam->speedYFraction = u8(f + 0x3c);
        } else {
            const u8 f = oam->speedYFraction;
            if (f < u8(f - 0x3c)) {
                --oam->speedY;
                if (s8(oam->speedY) < 0) {
                    oam->speedY = 0;
                    oam->flags &= ~Sprite::kSpeedYNegative;
                }
            }
            oam->speedYFraction = u8(f - 0x3c);
        }
    }
}

void EffectPool::Free(u32 i) {
    slots_[i].oam->flags |= Sprite::kFree;
    slots_[i].active = 0;
    --count_;
}

void EffectPool::MoveTo(u32 i, const Entity::Position& p) {
    SpriteOam* oam = slots_[i].oam;
    oam->x = s16(p.x >> 8);
    oam->xFraction = u8(p.x);
    oam->y = s16(p.y >> 8);
    oam->yFraction = u8(p.y);
}

void EffectPool::Clear() {
    for (Slot& s : slots_) {
        if (s.active) {
            s.oam->flags |= Sprite::kFree;
            s.active = 0;
        }
    }
}

// ------------------------------------------------------------------ TimedSprite
const TimedSprite::SM::State TimedSprite::kAliveState = {
    &TimedSprite::AliveState_Enter, &TimedSprite::AliveState_Update,
    &TimedSprite::AliveState_Exit, "AliveState"};
const TimedSprite::SM::State TimedSprite::kDeadState = {
    &TimedSprite::DeadState_Enter, &TimedSprite::DeadState_Update,
    &TimedSprite::DeadState_Exit, "DeadState"};

TimedSprite::TimedSprite(const u32& resource, const Fixed& x, const Fixed& y, u8 layer,
                         u8 priority, u8 arg6, u8 arg7, const u32& animation,
                         const u32& endAnimation, const u32& frames)
    : Entity(0xffff, 0, 0, 0x20), endAnimation_(endAnimation) {
    sprite_ = Sprite::Create(u16(resource), x, y, layer, priority, arg6, arg7);
    sprite_->SetAnimation(u8(animation));
    clock_.remaining.SetFrames(frames);
    sm_.Start(this, kAliveState);
}

TimedSprite::~TimedSprite() {
    if (sprite_) sprite_->Release();
}

void TimedSprite::AliveState_Update() {
    if (clock_.remaining.TotalFrames() == 0) sm_.Change(this, kDeadState);
    else clock_.remaining.Tick();
}

void TimedSprite::DeadState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) Destroy();
}

void EmptyStub0800cbdc() {}  // 0x0800cbdc: no callers found

}  // namespace game
