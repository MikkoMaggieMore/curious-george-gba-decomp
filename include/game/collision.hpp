// Collision box types as the placed triggers use them. The collision manager
// itself (0x03001fa4) is in physics.hpp.
#pragma once
#include "game/physics.hpp"

namespace game {

// Box lists that collide with each other. Trigger boxes use list 3.
enum CollisionGroup : u8 { kGroupTrigger = 3 };

}  // namespace game
