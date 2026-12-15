// HUD objects: gauges and numeric displays placed by level data. They slide
// on screen when their value changes and listen to the player for updates.
// Hand-converted from the ROM (0x08025ba0..0x08027948); see src/game/hud.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/placed_timer.hpp"         // Countdown
#include "game/side_scrolling_player.hpp"  // PlayerObserver
#include "game/sprite.hpp"

namespace game {

// The slide-out every HUD object embeds (0x18 bytes, vtable 0x02002f04). After
// Restart() it moves out by `distance` (8 px a frame) for two seconds, then, if
// it slides back, returns at 1 px a frame.
class HudSlide {
 public:
    HudSlide(Fixed distance, bool slidesBack)  // 0x08026464
        : distance_(distance), target_(distance), slidesBack_(slidesBack) {}
    virtual ~HudSlide() {}                     // 0x0802647c
    virtual void Restart() { frames_ = 0; }    // 0x08026500
    virtual void Update();                     // 0x0802649c
    s32 offset() const { return FromFixed(offset_); }  // 0x08026508

 private:
    static constexpr u32 kHoldFrames = 120;
    Fixed distance_;          // +0x00
    Fixed offset_ = 0;        // +0x04
    u32   frames_ = kHoldFrames;  // +0x08
    Fixed target_;            // +0x0c
    bool  slidesBack_;        // +0x10
};

// HUDGauge (0x08025ba0..): a sprite whose animation shows how far `value`
// is between `empty` and `full` (animation 0 when the value is 0 or less, else
// 1..count-1). Values are 16.16 fixed point. Only used as MsgDrivenGauge's base.
class HUDGauge : public Entity {
 public:
    GAME_PLACED_CLASS(HUDGauge)
    HUDGauge(s32 empty, s32 full, s32 value, Fixed x, Fixed y, u16 sprite, u32, u32, u16 type);  // 0x08025bc0
    ~HUDGauge() override;                                                                       // 0x08025c7c
    void Update() override {}                                                                   // 0x08025e28

 protected:
    void Refresh();  // 0x08025cbc

    Fixed screenX_;                  // +0x2c
    Fixed screenY_;                  // +0x30
    s32 full_;                       // +0x34
    s32 empty_;                      // +0x38
    s32 animations_ = 0;             // +0x3c (animation count - 1), 16.16
    s32 value_;                      // +0x40
    Sprite* sprite_ = nullptr;       // +0x44
};

// MsgDrivenGauge (0x08027210..): a gauge fed by player events. Its kind picks
// which value it tracks.
struct MsgDrivenGaugeDef : PlacedObjectDef {
    u8    slidesBack;     // +0x14
    u8    pad15[3];
    Fixed hideDelay;      // +0x18 seconds, 24.8 (loaded, never counted down here)
    u8    kind;           // +0x1c see MsgDrivenGauge::Kind
    u8    pad1d[3];
    u8    slideDistance;  // +0x20 pixels
    u8    pad21[3];
    TargetList onShowHide;  // +0x24 sent kMsgShown / kMsgHidden
};

class MsgDrivenGauge : public HUDGauge, public HudSlide, public PlayerObserver {
 public:
    enum Kind : u8 {
        kHealth = 0,     // full = MaxHealth(), value = Health(); event 0
        kCount16 = 1,    // full = 16, starts empty; event 2
        kPlayerValue9 = 5,  // full = Value10(), value = Value9(); event 3
        kTwoStep = 6,    // full = 2, starts empty; event 4
        // kinds 2-4 are inert: they never register with the player
    };

    GAME_CLASS(MsgDrivenGauge, HUDGauge)
    static Entity* Create(u32 x, u32 y, u32 c, u32 d, u16 type, const PlacedObjectDef* def);  // 0x0802756c
    MsgDrivenGauge(Fixed x, Fixed y, u32 c, u32 d, u16 type, const PlacedObjectDef* def);     // 0x08027230
    ~MsgDrivenGauge() override;                                                              // 0x080274f0
    void Update() override;                                                                  // 0x080275ac
    void HandleMessage(Entity* sender, u32 msg) override;                                    // 0x080278dc
    void Restart() override;                                                                 // 0x08027718

    void OnEvent00(u32 value) override;  // 0x080275dc
    void OnEvent01(u32) override {}      // 0x0802761c
    void OnEvent02(u32 value) override;  // 0x08027620
    void OnEvent03(u32 value) override;  // 0x08027664
    void OnEvent04(u32 value) override;  // 0x08027694
    void OnEvent13() override;           // 0x080276d8

 private:
    static u16 SpriteFor(const MsgDrivenGaugeDef* def);  // 0x080278a0
    bool Frozen() const;   // the health gauge ignores everything in HUD mode 3
    void SetValue(s32 value);
    void Show();           // 0x0802786c
    void Hide();           // 0x08027834

    const MsgDrivenGaugeDef* def_;   // +0x68
    Countdown hideTimer_;            // +0x6c
    bool observing_ = false;         // +0x74
    u8 unknown75_ = 0;               // +0x75
    u8 unknown7c_ = 1;               // +0x7c
};

// HUDNumericDisplay (0x08026740..): a number drawn with one sprite per digit,
// optionally as m:ss, with an icon. It counts towards a new value at a fixed
// speed or jumps to it, and tells targets when the value changes and when the
// count arrives.
//   kMsgShown / kMsgHidden  show / hide it
//   0xfe6                   jump to the target value
//   anything else           the new value
struct HUDNumericDisplayDef : PlacedObjectDef {
    u8    slidesBack;     // +0x14
    u8    pad15[7];
    u8    digits;         // +0x1c
    u8    clockFormat;    // +0x1d show m:ss (takes one more sprite)
    u8    unknown1e;      // +0x1e copied, never read
    u8    slideDistance;  // +0x1f pixels
    s32   kind;           // +0x20 icon and event selection (low byte used)
    TargetList onChange;  // +0x24 sent kMsgTrigger when a new value arrives
    TargetList onReached; // +0x2c sent kMsgTrigger when the count reaches it
    Fixed countSpeed;     // +0x34 per frame; 0 to jump
};

class HUDNumericDisplay : public Entity, public HudSlide, public PlayerObserver {
 public:
    static constexpr u32 kMsgJump = 0xfe6;
    static constexpr u32 kMaxDigits = 6;

    GAME_PLACED_CLASS(HUDNumericDisplay)
    static Entity* Create(u32 x, u32 y, u32 c, u32 d, u16 type, const PlacedObjectDef* def);  // 0x08026760
    HUDNumericDisplay(s32 initial, u32 digits, Fixed x, Fixed y, u32 c, u32 d, u16 type,
                      const PlacedObjectDef* def, bool clockFormat);                          // 0x080267b0
    ~HUDNumericDisplay() override;                                                           // 0x0802690c
    void Update() override;                                                                  // 0x08026a0c
    void OnLevelLoaded() override;                                                           // 0x080269a0
    void HandleMessage(Entity* sender, u32 msg) override;                                    // 0x08026c34
    virtual void Step();                                                                     // slot 26 0x08027118

    void OnEvent14() override;  // 0x08027018
    void OnEvent15() override;  // 0x08027030
    void OnEvent16() override;  // 0x08027048
    void OnEvent17() override;  // 0x0802706c

 private:
    void SetTarget(Fixed target);
    void LayoutDigits(u32 count);         // 0x08026ce4
    void CreateDigit(Sprite** slot);      // 0x08026d94
    static void ReleaseSprite(Sprite** slot);  // 0x08026df8
    void CreateIcon();                    // 0x08026e1c
    void Hide();                          // 0x08026ebc
    void Show();                          // 0x08026f48
    void SendChanged() { SendMessageToTargets(&def_->onChange, this, kMsgTrigger); }   // 0x08026fe0
    void SendReached() { SendMessageToTargets(&def_->onReached, this, kMsgTrigger); }  // 0x08026ff4
    void FormatText();                    // 0x080270a4

    bool counting_ = false;          // +0x4c (nothing in the class sets it)
    Fixed shown_;                    // +0x50
    Fixed target_ = 0;               // +0x54
    const HUDNumericDisplayDef* def_;  // +0x58
    u8  digitCount_ = kMaxDigits;    // +0x5c
    u16 textLength_ = 0;             // +0x5e
    bool hidden_ = false;            // +0x60
    u8  unknown61_;                  // +0x61
    bool clockFormat_;               // +0x62
    bool dirty_ = true;              // +0x63
    u32 digitSprite_;                // +0x64
    Sprite* digits_[kMaxDigits] = {};  // +0x68
    char text_[6] = {};              // +0x80 (sprintf writes past it for long numbers, as in the ROM)
    Fixed step_;                     // +0x88
    Fixed screenX_;                  // +0x8c
    Fixed screenY_;                  // +0x90
    u8  kind_;                       // +0x94
    Sprite* icon_ = nullptr;         // +0x98
};

}  // namespace game
