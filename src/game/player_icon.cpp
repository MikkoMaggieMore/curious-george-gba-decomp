// PlayerIcon (0x0800cbe0..0x0800d324): the emote icon over the player's head.
// Hand-converted from the ROM.
#include "game/side_scrolling_player.hpp"
#include "game/sound.hpp"

namespace game {

namespace {
constexpr u16 kIconSprite = 0x22;
constexpr u8 kHide = 9;
constexpr Fixed kAbovePlayer = 0x2000;  // 32 pixels

Entity::Position IconPosition() {
    Sprite* player = gPlayer->sprite();
    return {player->x(), player->y() - kAbovePlayer};
}
}  // namespace

const PlayerIcon::SM::State PlayerIcon::kInactiveState = {
    &PlayerIcon::InactiveState_Enter, &PlayerIcon::InactiveState_Update,
    &PlayerIcon::InactiveState_Exit, "InactiveState"};
const PlayerIcon::SM::State PlayerIcon::kAppearingState = {
    &PlayerIcon::AppearingState_Enter, &PlayerIcon::AppearingState_Update,
    &PlayerIcon::AppearingState_Exit, "AppearingState"};
const PlayerIcon::SM::State PlayerIcon::kVisibleState = {
    &PlayerIcon::VisibleState_Enter, &PlayerIcon::VisibleState_Update,
    &PlayerIcon::VisibleState_Exit, "VisibleState"};
const PlayerIcon::SM::State PlayerIcon::kDissapearingState = {
    &PlayerIcon::DissapearingState_Enter, &PlayerIcon::DissapearingState_Update,
    &PlayerIcon::DissapearingState_Exit, "DissapearingState"};

PlayerIcon::PlayerIcon() { sm_.Start(this, kInactiveState); }

PlayerIcon::~PlayerIcon() { ReleaseSprite(); }

void PlayerIcon::ReleaseSprite() {
    if (sprite_) {
        sprite_->Release();
        sprite_ = nullptr;
    }
}

void PlayerIcon::Update() {
    if (sprite_) {
        const Entity::Position p = IconPosition();
        sprite_->SetFixedPosition(p.x, p.y);
    }
    sm_.Update(this);
}

void PlayerIcon::Show(u8 icon) {
    icon_ = icon;
    if (icon == kHide) sm_.Change(this, kDissapearingState);
    else sm_.Change(this, kAppearingState);
}

void PlayerIcon::InactiveState_Enter() { ReleaseSprite(); }

void PlayerIcon::AppearingState_Enter() {
    if (!sprite_) {
        const Entity::Position p = IconPosition();
        sprite_ = Sprite::Create(kIconSprite, p.x, p.y, true);
    }
    sprite_->SetAnimation(0);
    PlayAppearSound(true);
}

void PlayerIcon::AppearingState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) sm_.Change(this, kVisibleState);
}

// Icon number to animation (3 and anything above 8 show animation 7).
void PlayerIcon::VisibleState_Enter() {
    static const u8 kAnimations[9] = {7, 8, 2, 7, 6, 3, 4, 1, 9};
    sprite_->SetAnimation(7);
    if (icon_ < 9) sprite_->SetAnimation(kAnimations[icon_]);
}

void PlayerIcon::DissapearingState_Enter() {
    sprite_->SetAnimation(5);
    PlayAppearSound(false);
}

void PlayerIcon::DissapearingState_Update() {
    if (sprite_->oam()->flags & Sprite::kFinished) sm_.Change(this, kInactiveState);
}

}  // namespace game
