#include "render/crop_layers.h"

#include "core.h"
#include "emit_memory.h"
#include "entry/session.h"
#include "ordering_table.h"
#include "render/guest_ordering_table.h"

#include <algorithm>

namespace tomba::render {
namespace {

std::uint32_t poolOffset(Core &core) {
  return psx::gpu::mainRamOffsetOf(PacketPool(psx::present::EmitMemory(core)).cursor());
}

// What a packet's names are kept under: its main-RAM offset, with the take of one the host took over above it.
std::uint32_t keyOf(std::uint32_t packet) {
  return packet & 0x7FFFFFFCu;
}

std::uint32_t takenKey(std::uint32_t key, std::uint32_t take) {
  return keyOf(psx::gpu::HostPackets::takenName(key, take));
}

} // namespace

void CropLayers::beginPass() {
  pass_ = {};
}

void CropLayers::beginReplay() {
  replaying_ = true;
  replayStartedOver_ = false;
  replay_ = {};
}

void CropLayers::endReplays() {
  replaying_ = false;
}

bool CropLayers::uiPacket(std::uint32_t packet) const {
  const std::uint32_t key = keyOf(packet);
  const auto holds = [key](const Named &named) {
    return std::ranges::any_of(named.ui, [key](const Range &range) {
      return key >= range.begin && key < range.end;
    });
  };
  // A replay links the pass's update-block packets as they are, below the pool bytes it takes itself.
  return (replaying_ && holds(replay_)) || (!(replaying_ && replayStartedOver_) && holds(pass_));
}

void CropLayers::glyph(std::uint32_t packet, std::uint8_t font) {
  auto &glyphs = naming().glyphs;
  const std::uint32_t key = keyOf(packet);
  glyphs.emplace(std::ranges::upper_bound(glyphs, key, {}, &std::pair<std::uint32_t, std::uint8_t>::first), key, font);
}

std::optional<std::uint8_t> CropLayers::glyphFont(std::uint32_t packet) const {
  const std::uint32_t key = keyOf(packet);
  const auto fontIn = [key](const Named &named) -> std::optional<std::uint8_t> {
    const auto glyph = std::ranges::lower_bound(named.glyphs, key, {}, &std::pair<std::uint32_t, std::uint8_t>::first);
    return glyph != named.glyphs.end() && glyph->first == key ? std::optional(glyph->second) : std::nullopt;
  };
  if (replaying_) {
    if (const std::optional<std::uint8_t> font = fontIn(replay_)) {
      return font;
    }
    if (replayStartedOver_) {
      return std::nullopt;
    }
  }
  return fontIn(pass_);
}

void CropLayers::name(std::uint32_t begin, std::uint32_t end) {
  if (end <= begin) {
    return;
  }
  std::vector<Range> &ranges = naming().ui;
  if (!ranges.empty() && ranges.back().end == begin) {
    ranges.back().end = end;
    return;
  }
  ranges.push_back({.begin = begin, .end = end});
}

void CropLayers::Named::rename(std::uint32_t begin, std::uint32_t end, std::uint32_t take) {
  for (Range &range : ui) {
    if (range.begin >= begin && range.end <= end) {
      range = {.begin = takenKey(range.begin, take), .end = takenKey(range.end, take)};
    }
  }
  for (auto &[key, font] : glyphs) {
    if (key >= begin && key < end) {
      key = takenKey(key, take);
    }
  }
  std::ranges::stable_sort(glyphs, {}, &std::pair<std::uint32_t, std::uint8_t>::first);
}

void CropLayers::tookOver(std::uint32_t begin, std::uint32_t end, std::uint32_t take) {
  const std::uint32_t low = keyOf(psx::gpu::mainRamOffsetOf(begin));
  const std::uint32_t high = keyOf(psx::gpu::mainRamOffsetOf(end));
  if (depth_ != 0) {
    name(scopeBegin_, high);
    scopeBegin_ = low;
  }
  if (replaying_ && !replayStartedOver_) {
    // The pass's update-block packets the replay linked were taken over with its own.
    replayStartedOver_ = true;
    replay_.ui.insert(replay_.ui.end(), pass_.ui.begin(), pass_.ui.end());
    replay_.glyphs.insert(replay_.glyphs.end(), pass_.glyphs.begin(), pass_.glyphs.end());
  }
  naming().rename(low, high, take);
}

CropLayers::Scope::Scope(Core &core) : core_(core) {
  CropLayers &layers = sessionOf(&core_).cropLayers;
  if (layers.depth_++ == 0) {
    layers.scopeBegin_ = poolOffset(core);
  }
}

CropLayers::Scope::~Scope() {
  CropLayers &layers = sessionOf(&core_).cropLayers;
  if (--layers.depth_ == 0) {
    layers.name(layers.scopeBegin_, poolOffset(core_));
  }
}

void uiDrawScoped(Core *core, psx::cpu::NativeFunction body) {
  const CropLayers::Scope scope(*core);
  body(core);
}

} // namespace tomba::render
