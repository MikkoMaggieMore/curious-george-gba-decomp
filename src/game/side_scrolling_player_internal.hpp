// Shared by the SideScrollingPlayer source files.
#pragma once
#include "game/side_scrolling_player.hpp"

namespace game {

using Player = SideScrollingPlayer;

namespace player_detail {
constexpr u16 kKeyA = 0x001, kKeyB = 0x002, kKeySelect = 0x004, kKeyRight = 0x010, kKeyLeft = 0x020,
              kKeyUp = 0x040, kKeyDown = 0x080, kKeyR = 0x100, kKeyL = 0x200;
constexpr u8 kTileWater = 3;
constexpr u8 kTileMonkeyBars = 6;
constexpr u8 kTileCrawlSpace = 8;  // a low ceiling he must crawl under
}  // namespace player_detail
using namespace player_detail;

}  // namespace game
