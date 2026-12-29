#include "wide_window.h"

#include "core.h"
#include "guest_widescreen_projection.h"

#include <algorithm>

namespace tomba::wide_window {

psx::present::CullWindow drawWindow(Core *core) {
  const psx::present::HorizontalMargins drawn = psx::present::frameWindows(*core).drawn;
  return {.left = -drawn.left, .right = kGuestWidth + drawn.right};
}

int marginColumns(Core *core) {
  const psx::present::HorizontalMargins drawn = psx::present::frameWindows(*core).drawn;
  return std::max(drawn.left, drawn.right);
}

} // namespace tomba::wide_window
