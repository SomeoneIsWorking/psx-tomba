#include "scene/cutscene_fast_forward.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "input/pad_edges.h"
#include "native_dispatch.h"
#include "render/letterbox_bars.h"

namespace tomba {
namespace {

constexpr std::uint32_t kBoxState = 5u;
constexpr std::uint8_t kTyping = 1u;
constexpr std::uint8_t kPageShown = 2u;

// A typing or finished page takes the confirm press a tap would give: the line completes, then the page turns. The game
// takes only Circle here and Cross on every menu page; Cross turns the page too, so Space and Enter go on everywhere.
void dialogBoxStep(Core *core) {
  const std::uint32_t box = core->r[4];
  const std::uint16_t pressed = core->mem_r16(PadEdges::kPressed);
  const std::uint8_t state = core->mem_r8(box + kBoxState);
  const bool wanted = sessionOf(core).cutsceneFastForward.held() || (pressed & PadEdges::kCross) != 0u;
  const bool turn = wanted && (state == kTyping || state == kPageShown);
  if (turn) {
    core->mem_w16(PadEdges::kPressed, pressed | core->mem_r16(PadEdges::kConfirmMask));
  }
  psx::cpu::callOriginalToReturn(
      *core, CutsceneFastForward::kDialogBoxStep, psx::cpu::ExecutionBudget::currentTurn(*core), "CutsceneFastForward");
  if (turn) {
    core->mem_w16(PadEdges::kPressed, pressed);
  }
}

} // namespace

int CutsceneFastForward::passes(Core &core) {
  const bool scene = core.mem_r8(render::LetterboxBars::kCue) == 1u;
  const bool square = (core.mem_r16(PadEdges::kCurrent) & PadEdges::kSquare) != 0;
  released_ = scene && (released_ || !square);
  held_ = released_ && square;
  return held_ ? kPasses : 1;
}

void CutsceneFastForward::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kDialogBoxStep, "ov_dialogBoxStep", dialogBoxStep);
}

} // namespace tomba
