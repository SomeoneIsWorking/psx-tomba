// game/ui/boss_gauge.h — a boss's hit points in the vitality gauge's own art (plan 0076): FUN_80025934's segments,
// digit, ring and disc, drawn with the boss's count at the picture's right, mirrored from the player's at the left.
#pragma once

#include <cstdint>

class Core;

namespace tomba {

class BossGauge {
public:
  // Called in place of a second FUN_80025934 with the same gauge block (a0): `left` of `round` segments full.
  static void draw(Core &core, std::uint32_t block, int left, int round);
};

} // namespace tomba
