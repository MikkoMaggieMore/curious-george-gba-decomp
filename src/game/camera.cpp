// The camera (0x03002008) and the Follower point the player steers it with.
// Hand-converted from the ROM (0x080007b0..0x08001274).
#include "game/display.hpp"
#include "game/player_interface.hpp"
#include "game/side_scrolling_player.hpp"  // Follower
#include "game/world.hpp"
#include "gba/hardware.hpp"

namespace game {

namespace {
constexpr Fixed kHalfWidth = 120 << 8, kHalfHeight = 80 << 8;
constexpr Fixed kMaxStep = 0x700;  // 7 pixels a frame

Fixed Clamp(Fixed v, Fixed limit) {  // 0x08001098: into [-limit, limit]
    if (v > limit) return limit;
    if (v < -limit) return -limit;
    return v;
}
}  // namespace

Camera::Camera() {}

void Camera::Create() { gCamera = new Camera; }
void Camera::Destroy() { delete gCamera; }

void Camera::Init(u32 layerIndex, Fixed cx, Fixed cy) {
    shake = 0;
    shakeFrames = 0;
    frozen = 0;
    clampX = 1;
    clampY = 1;
    x = cx;
    y = cy;
    layer = layerIndex;
    target = nullptr;
}

void Camera::ReleaseTarget() {
    if (!target) return;
    delete target;
    target = nullptr;
}

void Camera::SetTarget(CameraTarget* t) {
    ReleaseTarget();
    target = t;
}

void Camera::ClampToLevel(Entity::Position* p) const {
    if (clampX == 1) {
        const Fixed lo = gLevelLeft * 0x100 + kHalfWidth;
        if (p->x < lo) p->x = lo;
        const Fixed hi = gLevelRight * 0x100 - kHalfWidth - 0x100;
        if (p->x > hi) p->x = hi;
    }
    if (clampY == 1) {
        const Fixed lo = gLevelTop * 0x100 + kHalfHeight;
        if (p->y < lo) p->y = lo;
        const Fixed hi = gLevelBottom * 0x100 - kHalfHeight - 0x100;
        if (p->y > hi) p->y = hi;
    }
}

// Move toward the target's point, at most 7 pixels a frame on each axis,
// jittered while shaking. Levels that do not clamp x wrap round at the
// right edge.
void Camera::Update() {
    if (frozen == 1) return;
    BackgroundLayer* bg = gDisplay->map.layers[layer];
    if (shakeFrames == 0) shake = 0;
    else --shakeFrames;
    const Fixed cx = bg->ScrollX() + kHalfWidth;
    const Fixed cy = bg->ScrollY() + kHalfHeight;
    x = cx;
    y = cy;
    if (target) target->Aim(this);
    Entity::Position p = {x, y};
    ClampToLevel(&p);
    x = p.x;
    y = p.y;

    Fixed stepX = x - cx, stepY = y - cy;
    if (shake > 0) stepX += Random::Instance()->Range(0, shake - 1) - (shake >> 1);
    if (shake > 0) stepY += Random::Instance()->Range(0, shake - 1) - (shake >> 1);
    stepX = Clamp(stepX, kMaxStep);
    stepY = Clamp(stepY, kMaxStep);

    if (!clampX && cx + stepX > (gLevelRight + 120) * 0x100) {
        x -= gLevelRight * 0x100;
        gPlayerInterface->OnCameraWrapped();
    }
    Entity::Position step = {stepX, stepY};
    gDisplay->ScrollBy(step);
    dx = stepX;
    dy = stepY;
}

void Camera::SnapTo(const Entity::Position& p) {
    Entity::Position topLeft = p;
    ClampToLevel(&topLeft);
    topLeft.x -= kHalfWidth;
    topLeft.y -= kHalfHeight;
    const u16 dispcnt = REG_DISPCNT;  // the scroll set rewrites it
    gDisplay->SetScroll(&topLeft);
    REG_DISPCNT = dispcnt;
    x = topLeft.x;
    y = topLeft.y;
    if (target) target->Aim(this);
    Entity::Position none = {0, 0};
    gDisplay->ScrollBy(none);
    // Draw a frame there at once.
    WaitForVBlank();
    DrawSprites();
    RunTasks();
    RefreshDisplay();
    gLevel->StreamObjects();
    gLevel->RegeneratePogsAtView();
}

// The target Camera::Follow makes (0x10 bytes, vtable 0x02000764): the point
// the entity reports through slot 11, kept by a weak link at +0x04.
class EntityCameraTarget : public CameraTarget {
 public:
    explicit EntityCameraTarget(Entity* e) { link_.Set(e); }  // 0x0800c7c8
    void Aim(Camera* cam) override;                           // 0x0800c800
 private:
    WeakLink link_;  // +0x04 (vtable 0x0200077c)
};

CameraTarget* MakeEntityCameraTarget(Entity* e) { return new EntityCameraTarget(e); }

void EntityCameraTarget::Aim(Camera* cam) {
    Entity::Position p;
    link_.target->vf0B(&p);
    cam->x = p.x;
    cam->y = p.y;
}

void CameraOffsetTarget::Aim(Camera* cam) {
    cam->x += dx;
    cam->y += dy;
}

// ------------------------------------------------------------------ Follower
// Per axis: steer the velocity toward a sixteenth of the distance left (the
// change at most `accel`), limit it to `maxSpeed`, then move.
void Follower::Update() {
    auto axis = [](Fixed& pos, Fixed target, Fixed& v, Fixed maxSpeed, Fixed accel) {
        const Fixed distance = target - pos;
        v += Clamp(FixMul(distance, 0x10) - v, accel);  // 0x080011c8
        v = Clamp(v, maxSpeed);
        pos += v;
    };
    axis(pos.x, target.x, velocity.x, maxSpeed.x, accel.x);
    axis(pos.y, target.y, velocity.y, maxSpeed.y, accel.y);
}

Camera* gCamera = nullptr;  // 0x03002034 (original address)
}  // namespace game
