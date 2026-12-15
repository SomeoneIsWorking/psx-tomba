#include "object_cull.h"

#include "core.h"
#include "guest_widescreen_projection.h"
#include "r3000.h"
#include "resumable_guest_call.h"

#include <cstdint>

namespace tomba1 {
namespace {

using psx::cpu::kA0;
using psx::cpu::kA1;
using psx::cpu::kRa;

constexpr std::uint32_t kCullWithMargin = 0x80022C08u;
constexpr std::uint32_t kCullXWithMargin = 0x80022D3Cu;
constexpr std::uint32_t kCullFixed = 0x80022E44u;
// The camera's x and y the culls compare against.
constexpr std::uint32_t kCameraX = 0x1F800176u;
constexpr std::uint32_t kCameraY = 0x1F800186u;
// ObjCullRegister is 0x80022C08 with this margin.
constexpr std::int32_t kFixedMargin = 0x40;
constexpr std::int32_t kPictureColumns = 0x140;
constexpr std::int32_t kPictureRows = 0xF0;
// The object's active byte, its x record pointer (x at +2) and y.
constexpr std::uint32_t kActive = 0x00u;
constexpr std::uint32_t kXRecord = 0x40u;
constexpr std::uint32_t kY = 0x16u;

// Columns the drawn picture reaches past each side of the retail 320.
std::int32_t drawnMargin(Core &c) {
  const psx::present::HorizontalMargins edges = psx::present::frameWindows(c).drawn;
  return edges.left > edges.right ? edges.left : edges.right;
}

// 0x80022C08's compares at margin `m`: x then y, each a 16-bit wrapped difference against 2m plus the picture.
bool inWindow(Core &c, std::uint32_t object, std::int32_t xMargin, std::int32_t yMargin) {
  const std::uint32_t x = c.mem_r16(c.mem_r32(object + kXRecord) + 2u);
  const std::uint32_t y = c.mem_r16(object + kY);
  const std::int32_t dx = static_cast<std::int32_t>((x - c.mem_r16(kCameraX) + static_cast<std::uint32_t>(xMargin)) & 0xFFFFu);
  const std::int32_t dy = static_cast<std::int32_t>((c.mem_r16(kCameraY) - y + static_cast<std::uint32_t>(yMargin)) & 0xFFFFu);
  return dx <= 2 * xMargin + kPictureColumns && dy <= 2 * yMargin + kPictureRows;
}

// The original at `entry` with a1 = `margin`, as the guest calls it.
void callWithMargin(Core &c, const char *owner, std::uint32_t entry, std::int32_t margin) {
  c.r[kA1] = static_cast<std::uint32_t>(margin);
  psx::cpu::callOriginalResumingToReturn(c, owner, entry, c.r[kRa]);
}

// The margin the original is run with: the widened one only when the object passes the widened x and the retail y,
// so the y window stays the guest's.
std::int32_t marginFor(Core &c, std::uint32_t object, std::int32_t margin) {
  const std::int32_t wide = margin + drawnMargin(c);
  if (c.mem_r8(object + kActive) != 0u && !inWindow(c, object, margin, margin) && inWindow(c, object, wide, margin)) {
    return wide;
  }
  return margin;
}

// cullObjectToDrawList (object, margin).
void cullWithMargin(Core *core) {
  Core &c = *core;
  const auto margin = static_cast<std::int32_t>(static_cast<std::int16_t>(c.r[kA1]));
  callWithMargin(c, "ObjectCull::withMargin", kCullWithMargin, marginFor(c, c.r[kA0], margin));
}

// cullObjectToDrawListMargin (object, margin): x only.
void cullXWithMargin(Core *core) {
  Core &c = *core;
  const auto margin = static_cast<std::int32_t>(static_cast<std::int16_t>(c.r[kA1]));
  callWithMargin(c, "ObjectCull::xWithMargin", kCullXWithMargin, margin + drawnMargin(c));
}

// ObjCullRegister (object).
void cullFixed(Core *core) {
  Core &c = *core;
  callWithMargin(c, "ObjectCull::fixed", kCullWithMargin, marginFor(c, c.r[kA0], kFixedMargin));
}

} // namespace

bool installObjectCull(const InstallOverride &install) {
  return install(kCullWithMargin, "ObjectCull::withMargin", cullWithMargin) &&
         install(kCullXWithMargin, "ObjectCull::xWithMargin", cullXWithMargin) &&
         install(kCullFixed, "ObjectCull::fixed", cullFixed);
}

} // namespace tomba1
