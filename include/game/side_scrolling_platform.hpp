// SideScrollingPlatform (0x08030ef4..0x08031a38, 0x84 bytes, factory entry
// "Platform"): a moving platform. It travels at a fixed speed and turns round
// after a 1.5-second stop when it reaches a turn marker in the tile map (tile
// attribute 15 for left / right, 14 for up / down). Hand-converted from the
// ROM; see src/game/side_scrolling_platform.cpp.
#pragma once
#include "game/physics.hpp"
#include "game/side_scrolling_object.hpp"

namespace game {

struct PlatformDef : PlacedObjectDef {  // position at +0x06, sprite resource at +0x0a
    // +0x14 directions to start in (Platform::kLeft..kDown); 0 means up and left.
    u32 directions;
    s32 speedX;  // +0x18 8.8 pixels per frame
    s32 speedY;  // +0x1c
};

class SideScrollingPlatform : public SideScrollingObject {
 public:
    GAME_CLASS(SideScrollingPlatform, SideScrollingObject)
    // 0x08030f14: placed at the level data's position, not the factory's.
    static Entity* Create(u32 x, u32 y, u32 layer, u32 savedState, u16 type, const PlacedObjectDef* def);
    SideScrollingPlatform(u16 resource, Fixed x, Fixed y, u8 layer, u16 type, u32 savedState,
                          const PlatformDef* def);  // 0x08030f50
    ~SideScrollingPlatform() override;              // 0x080310c4
    void Update() override;                         // 0x08031100
    const char* GetStateName() const override { return sm_.name(); }  // 0x08031a24
    void OnTouch(HitBox*, SideScrollingCreature*, HitBox*) override {}  // 0x080311a4

    // Direction bits (level data and turn requests).
    enum : u32 { kLeft = 1, kRight = 2, kUp = 4, kDown = 8 };
    static constexpr u8 kStandBox = 2;      // hit box type others stand on
    static constexpr u8 kTurnX = 15, kTurnY = 14;  // tile attributes
    static constexpr s32 kTurnPause = 90;   // frames

 private:
    using SM = StateMachine<SideScrollingPlatform>;
    void MovingState_Enter() {}                 // 0x08031438
    void MovingState_Update();                  // 0x0803143c
    void MovingState_Exit() {}                  // 0x0803157c
    void ChangeDirectionState_Enter();          // 0x08031580
    void ChangeDirectionState_Update();         // 0x080315b0
    void ChangeDirectionState_Exit() {}         // 0x08031754
    static const SM::State kMovingState, kChangeDirectionState;

    void ReadBox();                             // 0x080311a8: the frame point of type 2
    void AddHitBox();                           // 0x08031210
    u8 TileAt(const Entity::Position& p) const; // 0x080312a8: 1 outside the map
    void CheckTurnMarkers();                    // 0x08031328
    void SetSpeeds(u32 directions);

    SM sm_;                       // +0x30
    const PlatformDef* def_;      // +0x64
    Body* body_ = nullptr;        // +0x68
    s32 boxX_ = 0, boxY_ = 0;     // +0x6c box offset from the sprite, pixels
    u32 boxWidth_ = 0, boxHeight_ = 0;  // +0x74
    s32 pause_ = 0;               // +0x7c frames left in ChangeDirectionState
    u32 turn_ = 0;                // +0x80 directions to go next (kLeft..kDown)
};

}  // namespace game
