// Two effects that nothing in this build uses (0x0804f004..0x0804f158 and
// 0x0804f460..0x0804f7e0): a water ripple on background 2, made from the
// HBlank interrupt, and a spark emitter tied to an object. Nothing calls
// either constructor or getter. Hand-converted from the ROM.
#include "game/display.hpp"
#include "game/engine.hpp"
#include "game/physics.hpp"
#include "game/side_scrolling_object.hpp"
#include "game/world_map.hpp"
#include "gba/hardware.hpp"

namespace game {

// ------------------------------------------------------------------ ripple
// Each line of background 2 is moved sideways by a wave that rolls down the
// screen. The VBlank handler sets up the frame and each HBlank moves the
// next line.

namespace {
// 0x0806deb4: 480 words (enough for any starting line), this 32-line wave
// repeated.
constexpr s8 kRippleWave[32] = {
    0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0,
    0, 0, -1, -1, -2, -2, -2, -2, -2, -2, -2, -2, -1, -1, 0, 0,
};
constexpr u32 kRippleSlot = 5;      // its slot in the interrupt table (0x0300299c)
constexpr u8 kRippleVBlankPriority = 4;
constexpr u8 kIrqHBlank = 1 << 1;   // REG_IE
constexpr u8 kDispstatHBlankIrq = 1 << 4;
}  // namespace

bool gRippleOn;        // 0x030020f4: set by the first VBlank, never read
s32 gRippleScrollX;    // 0x030020f8: background 2's x scroll this frame
u32 gRipplePhase;      // 0x030020fc: the wave's line at the top of the screen
u32 gRippleCounter;    // 0x03002100: phase * 4 (the wave moves a line every 4 frames)
u32 gRippleLine;       // 0x03002104

// 0x0804f03c: the HBlank interrupt handler.
void RippleHBlank() {
    ++gRippleLine;
    REG_BG2HOFS = u16(gRippleScrollX + kRippleWave[gRippleLine % 32]);
    INTR_CHECK = kIrqHBlank;
}

// 0x0804f0f8: on the VBlank handler list.
void RippleVBlank() {
    gRippleOn = true;
    gRippleScrollX = gDisplay->map.layers[2]->ScrollX() >> 8;
    gRipplePhase = gRippleCounter >> 2;
    ++gRippleCounter;
    if ((gRippleCounter >> 2) >= gba::SCREEN_H) gRippleCounter = 0;
    if (gRipplePhase >= gba::SCREEN_H) gRipplePhase = 0;
    gRippleLine = gRipplePhase;
}

// The ripple's interrupt source (0x94 bytes, vtable 0x020059dc). Its base,
// the interrupt sources (0x08060de0), holds a handler list (unused here),
// the interrupt-table slot at +0x8c and the vptr at +0x90.
class RippleInterrupt {
 public:
    static RippleInterrupt* Instance();   // 0x0804f080
    RippleInterrupt();                    // 0x0804f004
    // Slot 0 (0x0804f0a4): put Handler() in the interrupt table (0x08060e04)
    // and enable the HBlank interrupt.
    virtual void Enable();
    // Slot 1 (0x0804f0cc): restore the table's empty handler (0x08060e30)
    // and disable the HBlank interrupt.
    virtual void Disable();
    virtual void (*Handler())() { return RippleHBlank; }  // slot 2 0x0804f078

 private:
    u8 handlers_[0x80];   // HandlerList (0x08060f60)
    u8 unknown_80[0x8c - 0x80];
    u32 slot_ = kRippleSlot;  // +0x8c
};

RippleInterrupt* gRippleInterrupt = nullptr;  // 0x030020f0

void SetInterruptHandler(u32 slot, void (*handler)());  // 0x0300299c[slot]
void ClearInterruptHandler(u32 slot);                   // the empty handler 0x08060e49

RippleInterrupt* RippleInterrupt::Instance() {
    if (!gRippleInterrupt) new RippleInterrupt();
    return gRippleInterrupt;
}

RippleInterrupt::RippleInterrupt() {
    gRippleInterrupt = this;
    VBlankHandlers()->Add(RippleVBlank, kRippleVBlankPriority, 0);
}

void RippleInterrupt::Enable() {
    SetInterruptHandler(slot_, Handler());
    REG_IE = u16(REG_IE | kIrqHBlank);
    REG_DISPSTAT = u16(REG_DISPSTAT | kDispstatHBlankIrq);
}

void RippleInterrupt::Disable() {
    ClearInterruptHandler(slot_);
    REG_IE = u16(REG_IE & ~kIrqHBlank);
    REG_DISPSTAT = u16(REG_DISPSTAT & ~kDispstatHBlankIrq);
}

// ------------------------------------------------------------------ sparks
// While running, drops a spark every 5-9 frames from a random point on the
// top half of its object's sprite (they rise, then fall), and keeps a glow
// effect on the object.

namespace {
constexpr u32 kSparkResource = 0x21;
constexpr u32 kNoEffect = 32;      // EffectPool::Spawn's "full"
Fixed gSparkVyMin = -0x180;        // 0x03000100 (static constructor 0x0804f7d4)
Fixed gSparkVyMax = -0x100;        // 0x030000fc
}  // namespace

class SparkEmitter : public EngineListObject {
 public:
    explicit SparkEmitter(SideScrollingObject* owner);  // 0x0804f460
    ~SparkEmitter() override { owner_.Set(nullptr); }   // 0x0804f4a4
    void Update() override;                             // 0x0804f4fc
    void Start(s32 frames);   // 0x0804f64c: 0 runs until Stop()
    void Stop() { active_ = false; }                    // 0x0804f68c

 private:
    SideScrollingObject* owner() const { return static_cast<SideScrollingObject*>(owner_.target); }
    EffectDesc Effect(Fixed x, Fixed y) const;
    void SpawnSpark(u32 lifetime, Fixed vy, const Entity::Position& p);  // 0x0804f694
    void SpawnGlow(const Entity::Position& p);                           // 0x0804f734
    Entity::Position OwnerPosition() const {
        return {owner()->sprite()->x(), owner()->sprite()->y()};
    }

    bool active_ = false;      // +0x1c
    s32 framesLeft_ = 0;       // +0x20
    s32 nextSpark_ = 0;        // +0x24
    u32 glow_ = kNoEffect;     // +0x28 effect slot
    WeakLink owner_;           // +0x2c (vptr +0x30, target +0x34)
};

SparkEmitter::SparkEmitter(SideScrollingObject* owner) : EngineListObject(0x80) {
    owner_.Set(owner);
}

void SparkEmitter::Start(s32 frames) {
    framesLeft_ = frames;
    nextSpark_ = Random::Instance()->Range(0, 4) + 5;
    SpawnGlow(OwnerPosition());
    active_ = true;
}

void SparkEmitter::Update() {
    if (!active_) return;
    if (--nextSpark_ == 0) {
        const u32 lifetime = u32(Random::Instance()->Range(0, 59) + 60);
        const Fixed vy = Random::Instance()->Range(0, gSparkVyMax - gSparkVyMin - 1) + gSparkVyMin;
        Sprite* s = owner()->sprite();
        const Fixed quarterW = Fixed(s->FrameWidth() << 8) >> 2;
        const Fixed halfH = Fixed(s->FrameHeight() << 8) >> 1;
        const Fixed dx = Random::Instance()->Range(0, quarterW * 2 - 1) - quarterW;
        const Fixed dy = Random::Instance()->Range(0, halfH - 1) - halfH;
        const Entity::Position p = OwnerPosition();
        SpawnSpark(lifetime, vy, {p.x + dx, p.y + dy});
        nextSpark_ = Random::Instance()->Range(0, 4) + 5;
    }
    gEffects->MoveTo(glow_, OwnerPosition());
    if (framesLeft_ > 0 && --framesLeft_ == 0) Stop();
}

EffectDesc SparkEmitter::Effect(Fixed x, Fixed y) const {
    const SpriteOam* oam = owner()->sprite()->oam();
    EffectDesc d = {};
    d.resource = kSparkResource;
    d.layer = oam->layer;
    d.layerIndex = oam->layerIndex;
    d.priority = u32(oam->priority - 1);
    d.x = x;
    d.y = y;
    d.drag = 0x100;
    return d;
}

void SparkEmitter::SpawnSpark(u32 lifetime, Fixed vy, const Entity::Position& p) {
    EffectDesc d = Effect(p.x, p.y);
    d.vy = vy;
    d.lifetime = lifetime;
    d.gravity = 1;
    gEffects->Spawn(d);
}

void SparkEmitter::SpawnGlow(const Entity::Position& p) {
    EffectDesc d = Effect(p.x, p.y);
    d.endWithAnimation = 1;
    glow_ = gEffects->Spawn(d);
}

}  // namespace game
