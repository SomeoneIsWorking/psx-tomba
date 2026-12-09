// game/render/gradient_backdrop.cpp — A0E FUN_80114178, A0L FUN_8010BB64 and FUN_8010BCA8. See gradient_backdrop.h.
#include "gradient_backdrop.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "guest_ordering_table.h"
#include "libgpu_draw_mode.h"
#include "wide_window.h"
#include <cstdint>
#include <span>

namespace tomba::render {
namespace {

constexpr std::uint32_t kA0eEntry = 0x80114178u;
// FUN_80114178 and FUN_8010BCA8 share this 0x28-byte frame; FUN_8010BB64 is a leaf.
constexpr GuestFrameSpill kSpills[] = {{17, 0x1C}, {31, 0x20}, {16, 0x18}};
constexpr std::uint32_t kCameraPitch = 0x1F8000F0u; // s16
constexpr std::int32_t kPitchToScreenY = 0x8E8;
constexpr std::uint32_t kBandBytes = 0x24u;
constexpr std::uint32_t kBandTag = 0x08000000u;
constexpr std::uint32_t kDrawModeTag = 0x02000000u;
constexpr std::uint32_t kDrawModeBytes = 12u;
constexpr std::uint8_t kPolyG4 = 0x38u;
constexpr std::uint32_t kBackgroundBucket = 0x7FFu;
constexpr psx::cpu::GuestCallSite kA0eAfterBands{.entry = 0x80111E14u, .returnPc = 0x8011430Cu};

// Rows from the camera-pitch row, colours as the packets' BGR words.
struct Band {
  std::int32_t top;
  std::int32_t bottom;
  std::uint32_t topColour;
  std::uint32_t bottomColour;
};
constexpr Band kA0eBands[] = {
    {-120, 60, 0xAC0606u, 0xAC0606u},
    {60, 120, 0xAC0606u, 0xEA9898u},
    {120, 180, 0xEA9898u, 0x390000u},
    {180, 600, 0x390000u, 0x390000u},
};
// FUN_8010BB64 hangs A0E's bands with the first reaching 200 rows higher.
constexpr Band kA0lDayBands[] = {
    {-320, 60, 0xAC0606u, 0xAC0606u},
    {60, 120, 0xAC0606u, 0xEA9898u},
    {120, 180, 0xEA9898u, 0x390000u},
    {180, 600, 0x390000u, 0x390000u},
};
constexpr Band kA0lDuskBands[] = {
    {144, 204, 0xF8F8A8u, 0xF87C54u},
    {204, 264, 0xF87C54u, 0xBA3E2Au},
    {264, 464, 0xBA3E2Au, 0x7C0000u},
};

// Links `bands` into `bucket`, the first deepest, with `trailing` bytes reserved after them for the draw mode;
// returns the address past the bands.
std::uint32_t linkBands(Core *c,
                        const OrderingTable &ot,
                        const PacketPool &pool,
                        const psx::present::EmitMemory &memory,
                        std::span<const Band> bands,
                        std::uint32_t bucket,
                        std::uint32_t trailing) {
  const std::int32_t origin = (-(c->mem_r16s(kCameraPitch) * kPitchToScreenY)) >> 12;
  // Retail spans columns [0, 320); the record canvas widens that to its margins.
  const psx::present::CullWindow window = wide_window::drawWindow(c);
  std::uint32_t packet = pool.reserve(static_cast<std::uint32_t>(bands.size()) * kBandBytes + trailing);
  for (const Band &band : bands) {
    const auto top = static_cast<std::uint16_t>(origin + band.top);
    const auto bottom = static_cast<std::uint16_t>(origin + band.bottom);
    memory.mem_w32(packet + 0x04u, band.topColour | (std::uint32_t{kPolyG4} << 24));
    memory.mem_w16(packet + 0x08u, static_cast<std::uint16_t>(window.left));
    memory.mem_w16(packet + 0x0Au, top);
    memory.mem_w32(packet + 0x0Cu, band.topColour);
    memory.mem_w16(packet + 0x10u, static_cast<std::uint16_t>(window.right));
    memory.mem_w16(packet + 0x12u, top);
    memory.mem_w32(packet + 0x14u, band.bottomColour);
    memory.mem_w16(packet + 0x18u, static_cast<std::uint16_t>(window.left));
    memory.mem_w16(packet + 0x1Au, bottom);
    memory.mem_w32(packet + 0x1Cu, band.bottomColour);
    memory.mem_w16(packet + 0x20u, static_cast<std::uint16_t>(window.right));
    memory.mem_w16(packet + 0x22u, bottom);
    memory.mem_w32(packet, ot.head(bucket) | kBandTag);
    ot.setHead(bucket, packet);
    packet += kBandBytes;
  }
  return packet;
}

// The draw mode packet at `mode`, after the bands in the same bucket, in the caller's 0x28-byte frame.
void linkDrawMode(Core *c,
                  const OrderingTable &ot,
                  const PacketPool &pool,
                  const psx::present::EmitMemory &memory,
                  std::uint32_t mode,
                  std::uint32_t bucket) {
  pool.setCursor(mode);
  c->mem_w32(c->r[psx::cpu::kSp] + 0x10u, 0u); // SetDrawMode's fifth argument
  setDrawMode(memory, {.packet = mode, .drawOnDisplay = 0u, .dither = 1u, .texturePage = 0u, .window = 0u});
  memory.mem_w32(mode, ot.head(bucket) | kDrawModeTag);
  ot.setHead(bucket, mode);
  pool.setCursor(mode + kDrawModeBytes);
}

void emitA0e(Core *c) {
  GradientBackdrop::draw(c, GradientBackdrop::Sky::A0eArena);
}

} // namespace

void GradientBackdrop::draw(Core *c, Sky sky) {
  const psx::present::EmitMemory memory(*c);
  const PacketPool pool(memory);
  const OrderingTable ot = OrderingTable::active(memory);
  if (sky == Sky::A0lDay) {
    pool.setCursor(linkBands(c, ot, pool, memory, kA0lDayBands, kBackgroundBucket, 0u));
    return;
  }
  GuestFrame<0x28, 3> frame(c, kSpills);
  if (sky == Sky::A0lDusk) {
    const std::uint32_t nearer = kBackgroundBucket - 1u;
    linkDrawMode(c, ot, pool, memory, linkBands(c, ot, pool, memory, kA0lDuskBands, nearer, kDrawModeBytes), nearer);
    return;
  }
  linkDrawMode(c,
               ot,
               pool,
               memory,
               linkBands(c, ot, pool, memory, kA0eBands, kBackgroundBucket, kDrawModeBytes),
               kBackgroundBucket);
  psx::cpu::callGuestNow(*c, "GradientBackdrop::draw", kA0eAfterBands, ot.base());
}

void GradientBackdrop::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A0E", kA0eEntry, "&GradientBackdrop::emitA0e", &emitA0e);
}

} // namespace tomba::render
