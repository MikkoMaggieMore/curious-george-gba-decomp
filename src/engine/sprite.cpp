// Sprites (0x0805cfd8..0x0805e068), the list of every sprite
// (0x0805e264..0x0805ea54) and the sprite manager (0x0805ea54..0x0805eb50).
// The animation itself runs in the sprite bank (0x08063b28.., converted with
// that range); a Sprite owns one OAM shadow entry and reports animation ends
// and frame points to its listeners.
#include "game/display.hpp"
#include "game/sprite.hpp"

namespace game {

SpriteManager* gSpriteManager;   // 0x02000004
ObjectList* gAllSprites;         // 0x03002138, made on first use
BlockPool* gSpritePool;          // 0x03001334
Fixed gSpriteSpeed = 0x100;      // 0x03001330 (static constructor 0x0805dac8)

namespace {
SpriteBank* Bank() { return gSpriteManager->bank; }

ObjectList* AllSprites() {
    if (!gAllSprites) gAllSprites = new ObjectList;  // 0x08069850
    return gAllSprites;
}

// Scale an OAM entry's frame delay by a speed (0x100 = normal): the scaled
// delay goes to byte 10.
void ScaleTimer(SpriteOam* oam, Fixed speed) {
    u32 delay = u32(Bank()->FrameDelay(oam)) << 8;
    if (delay != 0) {
        oam->animSpeed = u8((u64(delay) * u64(s64(speed))) >> 16);
        oam->control |= Sprite::kScaledTimer;
    }
    if (speed == 0x100) oam->control &= ~Sprite::kScaledTimer;
}  // 0x0805d9b0

void ScaleTimerGlobally(SpriteOam* oam) { ScaleTimer(oam, gSpriteSpeed); }  // 0x0805da0c
}  // namespace

// ---------------------------------------------------------------------------
// Pool

bool InitSpriteResources() {  // 0x0805da8c
    gSpritePool = BlockPool::Create(0x24, 0x80, true);  // 0x08063a54
    gSpritePool->Reset();
    return gSpritePool != nullptr;
}

void ShutdownSpriteResources() { gSpritePool->Destroy(); }  // 0x0805dab4

void Sprite::operator delete(void* p) { gSpritePool->Free(p); }  // 0x0805da78

Sprite* Sprite::Create(u16 resource, Fixed x, Fixed y, bool worldSpace) {
    void* p = gSpritePool->Alloc();  // 0x0805da64
    return p ? new (p) Sprite(resource, x, y, worldSpace) : nullptr;
}

Sprite* Sprite::Create(u16 resource, Fixed x, Fixed y, u8 layerIndex, u8 layer, u8 drawOrder,
                       u8 worldSpace) {
    void* p = gSpritePool->Alloc();
    return p ? new (p) Sprite(resource, x, y, layerIndex, layer, drawOrder, worldSpace != 0) : nullptr;
}

// ---------------------------------------------------------------------------
// Construction

void Sprite::Init(u16 resource, Fixed x, Fixed y, bool worldSpace) {
    InitList(&listeners_);
    oam_ = Bank()->Allocate(resource);
    if (!worldSpace) oam_->flags |= kScreenFixed;
    SetFixedX(x);
    SetFixedY(y);
    oam_->control |= kControl40;
}

Sprite::Sprite(u16 resource, Fixed x, Fixed y, bool worldSpace) {  // 0x0805cfd8
    InitList(&listeners_);
    oam_ = Bank()->Allocate(resource);
    oam_->priority = 0x1f;
    if (!worldSpace) oam_->flags |= kScreenFixed;
    SetFixedX(x);
    SetFixedY(y);
    oam_->control |= kControl40;
    ListAdd(AllSprites(), this);  // 0x080513c0 (the ROM adds the node at +8)
}

Sprite::Sprite(u16 resource, Fixed x, Fixed y, u8 layerIndex, u8 layer, u8 drawOrder, bool worldSpace) {  // 0x0805d0b8
    Init(resource, x, y, worldSpace);
    oam_->layerIndex = layerIndex;
    oam_->layer = layer;
    oam_->priority = drawOrder;
    ListAdd(AllSprites(), this);
}

Sprite::~Sprite() {  // 0x0805d1c4
    ObjectList* all = AllSprites();
    if (all) ListRemove(all, this);
    oam_->flags |= kFree;  // the bank reuses the entry
    DestroyList(&listeners_);
}

// ---------------------------------------------------------------------------
// Animation

void Sprite::SelectAnimation(u8 n) {  // 0x0805d230
    oam_->animation = n;
    if (speed_ != 0x100 && oam_->animSpeed != 0) {
        u32 delay = u32(Bank()->FrameDelay(oam_)) << 8;
        oam_->animSpeed = u8((u64(delay) * u64(s64(speed_))) >> 16);
        oam_->control |= kScaledTimer;
    }
}

void Sprite::SetAnimation(u8 n) {  // 0x0805d298
    if (n != oam_->animation) RestartAnimation(n);
}

void Sprite::RestartAnimation(u8 n) {  // 0x0805d2bc
    ResetFrame();
    SelectAnimation(n);
}

void Sprite::SetFrame(u8 n) {  // 0x0805d2d8
    u8 count = Bank()->FrameCount(oam_);
    if (n >= count) n = count - 1;
    oam_->frame = n;
    oam_->frameTimer = 0;
    oam_->flags &= ~kFinished;
}

void Sprite::SetLastFrame() { SetFrame(Bank()->FrameCount(oam_) - 1); }  // 0x0805daf0

u8 Sprite::AnimationCount() const { return Bank()->resources[oam_->resource][0]; }  // 0x0805d350
u8 Sprite::Frame() const { return oam_->frame; }  // 0x0805d390
u8 Sprite::FrameCount() const { return Bank()->FrameCount(oam_); }  // 0x0805ded0
u16 Sprite::FrameWidth() const { return Bank()->FrameWidth(oam_); }  // 0x0805de38
u16 Sprite::FrameHeight() const { return Bank()->FrameHeight(oam_); }  // 0x0805de1c
u8 Sprite::FrameDelay() const { return Bank()->FrameDelay(oam_); }  // 0x0805de54
const SpriteFrame& Sprite::CurrentFrame() const { return *Bank()->Frame(oam_); }  // 0x0805db18
u8 Sprite::FrameHeightTiles() const { return reinterpret_cast<const u8*>(&CurrentFrame())[9]; }  // 0x0805db58
u8 Sprite::FrameWidthTiles() const { return reinterpret_cast<const u8*>(&CurrentFrame())[8]; }  // 0x0805db74

Entity::Position Sprite::FrameOrigin() const {  // 0x0805db90
    const u8* f = reinterpret_cast<const u8*>(&CurrentFrame());
    return {f[6], f[7]};
}

void Sprite::FrameBounds(s32 out[4]) const {  // 0x0805d314
    const u8* f = reinterpret_cast<const u8*>(&CurrentFrame());
    out[0] = -f[6];
    out[2] = f[8] * 8 - f[6];
    out[1] = -f[7];
    out[3] = f[9] * 8 - f[7];
}

const SpriteBox* Sprite::FirstBox() const {  // 0x0805d96c
    const SpriteFrame& f = CurrentFrame();
    return f.boxCount() ? f.boxes() : nullptr;
}

u8 Sprite::Width() const { return CurrentFrame().width; }

// The number of frames of another animation; the current one is put back.
u8 Sprite::FrameCountOf(u8 animation) {  // 0x0805de70
    u8 old = Animation();
    u8 frame = Frame();
    SetAnimation(animation);
    u8 count = Bank()->FrameCount(oam_);
    SelectAnimation(old);
    SetFrame(frame);
    return count;
}

// After the bank ran the animation: tell the listeners when it ended and,
// when asked for, about every point of the frame being shown.
void Sprite::Step() {  // 0x0805d398
    if (notifyEnd_ && (oam_->flags & kFinished)) NotifyAnimationEnd();
    if (notifyPoints_) {
        const SpriteFrame& f = CurrentFrame();
        const SpritePoint* p = f.points();
        for (u8 n = f.pointCount; n != 0; --n, ++p) NotifyFramePoint(p);
    }
}

void Sprite::NotifyAnimationEnd() {  // 0x0805d414
    listeners_.ForEach([this](void* l) { static_cast<SpriteListener*>(l)->OnAnimationEnd(this); });
}

void Sprite::NotifyFramePoint(const SpritePoint* point) {  // 0x0805d610
    listeners_.ForEach([this, point](void* l) { static_cast<SpriteListener*>(l)->OnFramePoint(this, point); });
}

// ---------------------------------------------------------------------------
// Points and boxes

bool Sprite::FindPoint(u8 type, Entity::Position* out) {  // 0x0805d818
    const SpriteFrame& f = CurrentFrame();
    const SpritePoint* p = f.points();
    for (u8 i = 0; i < f.pointCount; ++i, ++p) {
        if (p->type == type) {
            *out = {p->x, p->y};
            return true;
        }
    }
    return false;
}

bool Sprite::HasPoint(u8 type) {  // 0x0805d8fc
    Entity::Position unused;
    return FindPoint(type, &unused);
}

bool Sprite::PointFromOrigin(u8 type, Entity::Position* out) {  // 0x0805d880
    Entity::Position origin = FrameOrigin();
    if (!FindPoint(type, out)) return false;
    origin.x = (oam_->flags & kFlipped) ? origin.x - out->x : origin.x + out->x;
    origin.y += out->y;
    *out = origin;
    return true;
}

bool Sprite::HasBox(u8 type) {  // 0x0805d910
    SpriteBoxRange r = Boxes();
    for (; r.left != 0; --r.left, ++r.box)
        if (r.box->type == type) return true;
    return false;
}

SpriteBoxRange Sprite::Boxes() const {  // 0x0805dbc0
    const SpriteFrame& f = CurrentFrame();
    return {f.boxes(), f.boxCount()};
}

SpritePointRange Sprite::Points() const {  // 0x0805dc50  // 0x0805dc90 (0x0805dc50 also saves and restores the animation byte)
    const SpriteFrame& f = CurrentFrame();
    return {f.points(), f.pointCount};
}

SpritePointRange Sprite::PointsFrom(u8 type) const {  // 0x0805dbec
    SpritePointRange r = Points();
    while (r.left != 0 && r.point->type != type) {
        ++r.point;
        --r.left;
    }
    return r;
}

// ---------------------------------------------------------------------------
// State

void Sprite::SetSpeed(Fixed speed) {  // 0x0805da30
    speed_ = speed;
    ScaleTimer(oam_, speed);
}

void Sprite::SetGlobalSpeed(Fixed speed) {  // 0x0805da40
    gSpriteSpeed = speed;
    Bank()->ForEachOam(&ScaleTimerGlobally);
}

void Sprite::HideCounted() {  // 0x0805df0c
    if (hidden_ == 0) oam_->flags |= kHidden;
    ++hidden_;
}

void Sprite::ShowCounted() {  // 0x0805df2c
    if (hidden_ == 0 || --hidden_ == 0) oam_->flags &= ~kHidden;
}

void Sprite::Hold() {  // 0x0805dd78
    oam_->control |= kHeld;
    ++holdCount_;
}

void Sprite::Unhold() {  // 0x0805dd54
    if (holdCount_ == 0 || --holdCount_ == 0) oam_->control &= ~kHeld;
}

void Sprite::Stop() {  // 0x0805dd28
    oam_->flags &= ~kFinished;
    oam_->control |= kStopped;
}

void Sprite::SetControl40Cleared(bool on) {  // 0x0805dcd0
    if (on) oam_->control &= ~kControl40;
    else oam_->control |= kControl40;
}

void Sprite::SetFlag40(bool on) {  // 0x0805dcfc
    if (on) oam_->flags |= kFlag40;
    else oam_->flags &= ~kFlag40;
}

void Sprite::SetWorldSpace(bool on) {  // 0x0805df74
    if (on) oam_->flags &= ~kScreenFixed;
    else oam_->flags |= kScreenFixed;
}

void Sprite::SetScreenFixed(bool on) { SetWorldSpace(!on); }  // 0x0805df94

void Sprite::SetFacingRight(bool right) {  // 0x0805dff4
    oam_->flags &= ~kFlipped;
    if (!right) oam_->flags |= kFlipped;
}

void Sprite::UsePaletteOf(u16 resource) { Bank()->UsePalette(oam_, resource); }  // 0x0805db38
void Sprite::UseOwnPalette() { Bank()->UsePalette(oam_, oam_->resource); }  // 0x0805db1c

// ---------------------------------------------------------------------------
// Every sprite. The ROM's list holds the node at +8 of each sprite; here it
// holds the sprite itself (our layout differs). Each walk calls one slot.

namespace {
template <class Fn> void ForAllSprites(Fn fn) {
    AllSprites()->ForEach([&](void* sprite) { fn(static_cast<Sprite*>(sprite)); });
}
}  // namespace

void HideAllSprites() { ForAllSprites([](Sprite* s) { s->HideCounted(); }); }  // 0x0805e264  // 0x0805e264; slots 1-4 go through thunks 0x0805e05c, 0x0805e050, 0x0805e044, 0x0805e038
void ShowAllSprites() { ForAllSprites([](Sprite* s) { s->ShowCounted(); }); }  // 0x0805e460
void HoldAllSprites() { ForAllSprites([](Sprite* s) { s->Hold(); }); }  // 0x0805e65c
void UnholdAllSprites() { ForAllSprites([](Sprite* s) { s->Unhold(); }); }  // 0x0805e858

// ---------------------------------------------------------------------------
// The sprite manager

// 0x0805ea54 builds the bank (0x08063b28) and 0x0805ea84 tears it down;
// both are in src/engine/sprite_bank.cpp.

void SpriteManager::Clear() { bank->Clear(); }  // 0x0805ead4

void SpriteManager::Draw() {  // 0x0805eae0
    if (!bank) return;
    TileMap* map = (gDisplay && gDisplay->loaded) ? &gDisplay->map : nullptr;
    bank->Draw(map);
}

void DrawSprites() { gSpriteManager->Draw(); }  // 0x0805eae0

// The number of OAM entries in use: entries from the top whose attribute 0 is
// 0xa0 are unused.
u8 SpriteManager::UsedOamCount() {  // 0x0805eb14
    if (!bank || !bank->oam) return 0;
    u8 i = 127;
    while (bank->oam->entries[i].attr0 == 160) {
        if (--i == 0) break;
    }
    return u8(i + 1);
}

}  // namespace game
