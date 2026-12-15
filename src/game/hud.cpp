// HUD objects, hand-converted from the ROM (0x08025ba0..0x08027948).
#include "game/hud.hpp"
#include "game/world.hpp"

namespace game {

// ---------------------------------------------------------------- HudSlide

void HudSlide::Update() {
    if (frames_ < kHoldFrames) {
        ++frames_;
        target_ = distance_;
    } else {
        target_ = 0;
    }
    if (target_ > offset_) {
        offset_ += ToFixed(8);
    } else if (offset_ > target_ && offset_ > 0 && slidesBack_) {
        offset_ -= ToFixed(1);
    }
}

// ---------------------------------------------------------------- HUDGauge
const char* const HUDGauge::kTypeName = "HUDGauge";

HUDGauge::HUDGauge(s32 empty, s32 full, s32 value, Fixed x, Fixed y, u16 sprite, u32, u32, u16 type)
    : Entity(type, 0, 0, 0x20), screenX_(x), screenY_(y), full_(full), empty_(empty), value_(value) {
    sprite_ = Sprite::Create(sprite, x, y);
    if (sprite_) {
        sprite_->oam()->layer = HudSpriteLayer();
        sprite_->oam()->priority = 1;
        animations_ = (s32(sprite_->AnimationCount()) - 1) << 16;
    }
    Refresh();
}

HUDGauge::~HUDGauge() {
    if (sprite_) sprite_->Release();
}

void HUDGauge::Refresh() {
    u32 animation = 0;
    if (value_ > 0) {
        const s32 range = full_ > empty_ ? full_ - empty_ : empty_ - full_;
        if (range > 0) {
            const s32 fraction = (value_ - empty_) / (range >> 16);  // 16.16 (0x08067a2c)
            animation = u32((s64(fraction) * (animations_ - 0x10000)) >> 32) + 1;
        }
    }
    if (sprite_) {
        sprite_->SetAnimation(u8(animation));
        sprite_->SetFrame(0);
    }
}

// ---------------------------------------------------------------- MsgDrivenGauge
const char* const MsgDrivenGauge::kTypeName = "MsgDrivenGauge";

// Health gauge sprites, one per SaveData::field09() value (0x0806c640).
extern const u32 kHealthGaugeSprites[];

// Factory entry "MsgDrivenGauge" (table 0x0806a918).
Entity* MsgDrivenGauge::Create(u32 x, u32 y, u32 c, u32 d, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<MsgDrivenGauge, 0x80>())) MsgDrivenGauge(Fixed(x), Fixed(y), c, d, type, def);
}

u16 MsgDrivenGauge::SpriteFor(const MsgDrivenGaugeDef* def) {
    if (def->kind == kHealth) return u16(kHealthGaugeSprites[Save()->field09()]);
    return def->sprite;
}

MsgDrivenGauge::MsgDrivenGauge(Fixed x, Fixed y, u32 c, u32 d, u16 type, const PlacedObjectDef* def)
    : HUDGauge(0, 0, 0, x, y, SpriteFor(static_cast<const MsgDrivenGaugeDef*>(def)), c, d, type),
      HudSlide(ToFixed(static_cast<const MsgDrivenGaugeDef*>(def)->slideDistance),
               static_cast<const MsgDrivenGaugeDef*>(def)->slidesBack),
      def_(static_cast<const MsgDrivenGaugeDef*>(def)) {
    hideTimer_.Set(0, 0, 0);
    hideTimer_.SetSeconds(def_->hideDelay);

    switch (def_->kind) {
    case kHealth:
        full_ = gPlayerInterface->MaxHealth() << 8;
        Refresh();
        value_ = gPlayerInterface->Health() << 8;
        Refresh();
        gPlayerInterface->AddObserver(this);
        observing_ = true;
        sprite_->SetFrame(sprite_->FrameCount() - 1);
        if (Save()->field90() == 3) Hide();
        break;
    case kCount16:
        full_ = 16 << 16;
        Refresh();
        value_ = 0;
        Refresh();
        gPlayerInterface->AddObserver(this);
        observing_ = true;
        break;
    case kPlayerValue9:
        full_ = gPlayerInterface->Value10() << 8;
        Refresh();
        value_ = gPlayerInterface->Value9() << 8;
        Refresh();
        gPlayerInterface->AddObserver(this);
        observing_ = true;
        break;
    case kTwoStep:
        full_ = 2 << 16;
        Refresh();
        value_ = 0;
        Refresh();
        gPlayerInterface->AddObserver(this);
        observing_ = true;
        break;
    default:
        break;
    }
}

MsgDrivenGauge::~MsgDrivenGauge() {
    if (observing_ && gPlayerInterface) gPlayerInterface->RemoveObserver(this);
}

bool MsgDrivenGauge::Frozen() const {
    return def_->kind == kHealth && Save()->field90() == 3;
}

void MsgDrivenGauge::Update() {
    HudSlide::Update();
    sprite_->SetScreenY(FromFixed(screenY_) + offset());
}

void MsgDrivenGauge::HandleMessage(Entity*, u32 msg) {
    if (msg == kMsgShown && !Frozen()) Restart();
}

// Show the gauge and slide it out (restarting the hide delay).
void MsgDrivenGauge::Restart() {
    if (Frozen()) return;
    if (def_->slidesBack) {
        hideTimer_.SetSeconds(def_->hideDelay);
        Show();
    }
    HudSlide::Restart();
}

void MsgDrivenGauge::SetValue(s32 value) {
    value_ = value;
    Refresh();
    Restart();
}

void MsgDrivenGauge::OnEvent00(u32 value) {
    if (def_->kind == kHealth && u32(value_ >> 8) != value) SetValue(s32(value) << 8);
}

void MsgDrivenGauge::OnEvent02(u32 value) {
    const u32 v = u8(value);
    if (def_->kind == kCount16 && (v << 8) != u32(value_ >> 8)) SetValue(s32(v) << 16);
}

void MsgDrivenGauge::OnEvent03(u32 value) {
    if (def_->kind == kPlayerValue9) SetValue(s32(value) << 8);
}

void MsgDrivenGauge::OnEvent04(u32 value) {
    if (def_->kind == kTwoStep && u32(value_ >> 8) != value) SetValue(s32(value) << 8);
}

void MsgDrivenGauge::OnEvent13() {
    if (Save()->field90() != 3) Restart();
}

void MsgDrivenGauge::Show() {
    if (!sprite_->hidden()) return;
    sprite_->SetHidden(false);
    SendMessageToTargets(&def_->onShowHide, this, kMsgShown);
}

void MsgDrivenGauge::Hide() {
    if (sprite_->hidden()) return;
    sprite_->SetHidden(true);
    SendMessageToTargets(&def_->onShowHide, this, kMsgHidden);
}

// ---------------------------------------------------------------- HUDNumericDisplay
const char* const HUDNumericDisplay::kTypeName = "HUDNumericDisplay";

// Factory entry "HUDNumericDisplay" (table 0x0806a928).
Entity* HUDNumericDisplay::Create(u32 x, u32 y, u32 c, u32 d, u16 type, const PlacedObjectDef* def) {
    const auto* nd = static_cast<const HUDNumericDisplayDef*>(def);
    const u32 digits = nd->digits + (nd->clockFormat ? 1 : 0);  // room for the ':'
    return new (PoolAlloc(SizedFor<HUDNumericDisplay, 0x9c>())) HUDNumericDisplay(0, digits, Fixed(x), Fixed(y), c, d, type, def,
                                                   nd->clockFormat != 0);
}

HUDNumericDisplay::HUDNumericDisplay(s32 initial, u32 digits, Fixed x, Fixed y, u32, u32, u16 type,
                                     const PlacedObjectDef* def, bool clockFormat)
    : Entity(type, 0, 0, 0x20),
      HudSlide(ToFixed(static_cast<const HUDNumericDisplayDef*>(def)->slideDistance),
               static_cast<const HUDNumericDisplayDef*>(def)->slidesBack),
      shown_(ToFixed(initial)),
      def_(static_cast<const HUDNumericDisplayDef*>(def)),
      unknown61_(def_->unknown1e),
      clockFormat_(clockFormat),
      digitSprite_(def_->sprite),
      step_(def_->countSpeed),
      screenX_(x),
      screenY_(y),
      kind_(u8(def_->kind)) {
    if (digits < kMaxDigits) digitCount_ = u8(digits);
    LayoutDigits(digitCount_);
    CreateIcon();
    gPlayerInterface->AddObserver(this);
    if (kind_ == 2 && Save()->field90() == 4) OnEvent16();
}

HUDNumericDisplay::~HUDNumericDisplay() {
    LayoutDigits(0);
    if (icon_) icon_->Release();
    if (gPlayerInterface) gPlayerInterface->RemoveObserver(this);
}

// Create the first `count` digit sprites side by side from the first one's
// position, and release the rest.
void HUDNumericDisplay::LayoutDigits(u32 count) {
    s32 x = 0;
    for (u32 i = 0; i < kMaxDigits; ++i) {
        if (i >= count) {
            ReleaseSprite(&digits_[i]);
            continue;
        }
        CreateDigit(&digits_[i]);
        if (Sprite* digit = digits_[i]) {
            if (i == 0) x = FromFixed(digits_[0]->x());
            digit->SetScreenX(x);
            x += digit->Width();
        }
    }
}

void HUDNumericDisplay::CreateDigit(Sprite** slot) {
    *slot = Sprite::Create(u16(digitSprite_), screenX_, screenY_);
    if (*slot) {
        (*slot)->oam()->layer = gSession ? HudSpriteLayer() : 0;
        (*slot)->oam()->priority = 10;
    }
}

void HUDNumericDisplay::ReleaseSprite(Sprite** slot) {
    if (*slot) (*slot)->Release();
    *slot = nullptr;
}

void HUDNumericDisplay::CreateIcon() {
    static const u16 kIcons[] = {0x2d, 0x30, 0x34};  // sprite per kind 0-2; others have none
    icon_ = kind_ < 3 ? Sprite::Create(kIcons[kind_], screenX_, screenY_) : nullptr;
}

void HUDNumericDisplay::Hide() {
    for (Sprite* s : digits_)
        if (s) s->SetHidden(true);
    if (icon_) icon_->SetHidden(true);
    hidden_ = true;
}

void HUDNumericDisplay::Show() {
    for (Sprite* s : digits_)
        if (s) s->SetHidden(false);
    if (icon_) icon_->SetHidden(false);
    hidden_ = false;
}

void HUDNumericDisplay::FormatText() {
    const s32 value = FromFixed(shown_);
    if (clockFormat_) {
        const s32 minutes = value / 60, seconds = value % 60;
        textLength_ = u16(Sprintf(text_, seconds < 10 ? "%d:0%d" : "%d:%d", minutes, seconds));
    } else {
        textLength_ = u16(Sprintf(text_, "%d", value));
    }
    dirty_ = true;  // 0x0802708c
}

// Count one step towards the target.
void HUDNumericDisplay::Step() {
    shown_ += step_;
    if ((step_ < 0 && shown_ < target_) || (step_ > 0 && shown_ > target_)) shown_ = target_;
    if (shown_ == target_) SendReached();
    FormatText();
}

void HUDNumericDisplay::SetTarget(Fixed target) {
    target_ = target;
    if (shown_ != target_) SendChanged();
    if (const Fixed speed = def_->countSpeed) {
        step_ = target_ < shown_ ? -speed : speed;
        FormatText();
    } else {
        shown_ = target_;
        Step();
    }
}

void HUDNumericDisplay::OnLevelLoaded() {
    SetTarget(ToFixed(FromFixed(shown_)));
}

void HUDNumericDisplay::HandleMessage(Entity*, u32 msg) {
    switch (msg) {
    case kMsgShown:
        Show();
        break;
    case kMsgHidden:
        Hide();
        break;
    case kMsgJump:
        shown_ = target_;
        Step();
        break;
    default:
        SetTarget(ToFixed(s32(msg)));
        break;
    }
}

void HUDNumericDisplay::Update() {
    if (kind_ == 3 && Save()->field90() != 3) Hide();
    if (FromFixed(target_) != FromFixed(shown_) && counting_) Step();

    // Kind 2 switches to another digit font once it reaches 10.
    constexpr u32 kTensFont = 0x33;
    if (digitSprite_ != kTensFont && kind_ == 2 && FromFixed(shown_) == 10) {
        LayoutDigits(0);
        digitSprite_ = kTensFont;
        LayoutDigits(digitCount_);
    }

    if (dirty_) {
        dirty_ = false;
        if (kind_ == 2 && FromFixed(shown_) < 10) digits_[3]->RestartAnimation(0);
        // Right-align the text; unused leading digits show animation 0 ('0').
        s32 c = textLength_ < digitCount_ ? s32(textLength_) - digitCount_ : 0;
        for (u32 i = 0; i < digitCount_; ++i, ++c) {
            Sprite* digit = digits_[i];
            if (!digit) continue;
            if (c < 0) {
                digit->SetAnimation(0);
                continue;
            }
            const u8 ch = u8(text_[c]);
            if (u8(ch - '0') < 10) digit->SetAnimation(ch - '0');
            if (ch == ':') digit->SetAnimation(11);
            if (ch == '/') digit->SetAnimation(10);
        }
    }

    HudSlide::Update();
    const s32 y = FromFixed(screenY_) + offset();
    for (Sprite* s : digits_)
        if (s) s->SetScreenY(y);
    if (icon_) icon_->SetScreenY(y);
}

void HUDNumericDisplay::OnEvent14() {
    if (kind_ == 0) Restart();
}

void HUDNumericDisplay::OnEvent15() {
    if (kind_ == 1) Restart();
}

void HUDNumericDisplay::OnEvent16() {
    if (kind_ == 2) Restart();
    else if (kind_ == 1) Hide();
}

void HUDNumericDisplay::OnEvent17() {
    if (kind_ == 3) {
        Restart();
        Show();
    }
}

}  // namespace game
