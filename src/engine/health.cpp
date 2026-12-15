// Hit points (0x080528a4..0x080529da): the methods of Health, the small
// object SideScrollingCreature keeps its hit points in. Hand-converted from
// the ROM; only the constructor and destructor have callers.
#include "game/physics.hpp"

namespace game {

// 0x080528a4 is the constructor (inline in physics.hpp): hp = max = the
// argument, flag bits 0 and 1 cleared.

void Health::SetMax(s32 m) { max = m; }  // 0x080528e4

// 0x080528e8, 0x08052920 and 0x08052958 change the value, keep it at or
// below the maximum, and clear the "dead" bit when it is above zero. There
// is no lower limit: hurting can take the value below zero.
void Health::Heal(s32 n) {
    hp += n;
    if (hp > max) hp = max;
    if (hp > 0) flags &= ~1;
}
void Health::Hurt(s32 n) {
    hp -= n;
    if (hp > max) hp = max;
    if (hp > 0) flags &= ~1;
}
void Health::Set(s32 n) {
    hp = n;
    if (hp > max) hp = max;
    if (hp > 0) flags &= ~1;
}

void Health::SetFlag1(bool on) { flags = u8((flags & ~2) | ((on & 1) << 1)); }  // 0x0805298c
bool Health::Flag1() const { return (flags >> 1) & 1; }                         // 0x080529a4
void Health::SetDead(bool on) { flags = u8((flags & ~1) | (on & 1)); }          // 0x080529ac
bool Health::Dead() const { return flags & 1; }                                 // 0x080529c0
s32 Health::Max() const { return max; }                                         // 0x080529c8
s32 Health::Value() const { return hp; }                                        // 0x080529cc

}  // namespace game
