// game/ui/vitality_gauge.h — the vitality gauge's packets after FUN_80025934 draws them (tomba2-decomp
// `docs/notes/vitality-gauge.md`): the mirrored halves meet without sharing a column (issue 0086), and under the vector
// HP setting the ring, disc and segments are shapes and the digit lettering at the output's resolution (plan 0070).
#pragma once

#include "hud_anchor_packets.h"

#include <cstdint>

class Core;

namespace tomba {

class VitalityGauge {
public:
  // The gauge's packets `element` in the walk from `walkRoot`, moved `dx` columns by its anchoring.
  static void finish(Core &core, std::uint32_t walkRoot, psx::present::HudElementPackets element, int dx);
};

} // namespace tomba
