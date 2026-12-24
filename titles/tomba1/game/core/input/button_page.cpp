#include "button_page.h"

#include "core.h"
#include "game.h"
#include "guest_call.h"
#include "overlay_images.h"

#include <lucent/log.h>

namespace tomba1 {
namespace {

constexpr std::uint32_t kPageStep = 0x800E7960u;
constexpr std::uint32_t kOptionsDraw = 0x800E7EB0u; // optionsMenuDraw(row)
constexpr std::uint32_t kCurrentTask = 0x1F8001D4u;
// The title task's page (1 the options, 3 this one) and the page's own step: on the options, the selected row.
constexpr std::uint32_t kPage = 0x4Cu;
constexpr std::uint32_t kRow = 0x4Eu;
constexpr std::uint16_t kOptions = 1;
constexpr std::uint16_t kButtonsRow = 4;

} // namespace

bool ButtonPage::installOverlay(const InstallOverride &install, std::uint64_t content) {
  return content != kTitleOverlay || install(kPageStep, "ButtonPage::step", step);
}

void ButtonPage::step(Core *core) {
  const std::uint32_t task = core->mem_r32(kCurrentTask);
  core->mem_w16(task + kPage, kOptions);
  core->mem_w16(task + kRow, kButtonsRow);
  core->game->rml_overlay.setVisible(true);
  lucent::info("button-page", "the port's menu holds the buttons");
  psx::cpu::callGuestNow(*core, "ButtonPage::step", kOptionsDraw, kButtonsRow);
  core->r[2] = 0u;
}

} // namespace tomba1
