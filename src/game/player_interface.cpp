// The player as other objects see it (gPlayerInterface).
// Hand-converted from the ROM (0x08008c90..0x08008f58; the default slots
// 0x0800a624..0x0800a6e0 are inline in player_interface.hpp).
#include "game/player_interface.hpp"

namespace game {

PlayerInterface* gPlayerInterface;

PlayerInterface::PlayerInterface() {
    iflags_ &= ~3;
    gPlayerInterface = this;
    SetSaveField08(4);
}

PlayerInterface::~PlayerInterface() { gPlayerInterface = nullptr; }

void PlayerInterface::NotifyOutOfLives() {
    observers_.ForEach([](void* o) { static_cast<PlayerObserver*>(o)->OnEvent05(); });
}

void PlayerInterface::AddObserver(PlayerObserver* o) { ListAdd(&observers_, o); }  // 0x080513c0

void PlayerInterface::RemoveObserver(PlayerObserver* o) {
    if (observers_.lock == 0) {
        ListRemoveNow(&observers_, o);   // 0x080515f4
    } else {
        ListRemoveLater(&observers_, o); // 0x0805145c
    }
}
}  // namespace game
