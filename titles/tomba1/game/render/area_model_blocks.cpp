#include "area_model_blocks.h"

#include "context.h"
#include "core.h"
#include "guest_widescreen_projection.h"
#include "r3000.h"
#include "resumable_guest_call.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace tomba1 {
namespace {

using psx::cpu::kRa;

constexpr std::uint32_t kLinkHook = 0x8002DA2Cu;
constexpr std::uint32_t kList = 0x800B00F8u;
constexpr std::uint32_t kListCount = kList + 3u;
constexpr std::uint32_t kListBlocks = kList + 4u;
// Area 3's hook keeps a byte at +0x164, after the last pointer.
constexpr std::uint32_t kListCapacity = 0x58u;
// The room model.
constexpr std::uint32_t kModelPointer = 0x1F800330u;
constexpr std::uint32_t kPictureColumns = 320u;

struct Model {
  std::uint32_t base = 0;
  std::uint32_t count = 0;

  std::uint32_t block(Core &c, std::uint32_t index) const {
    return AreaModelList::block(c, base, index);
  }
};

// The listed blocks, marked by index.
std::array<bool, 256> listedBlocks(Core &c, const Model &model) {
  std::array<bool, 256> listed{};
  const std::uint32_t entries = c.mem_r8(kListCount);
  for (std::uint32_t entry = 0; entry < entries; ++entry) {
    const std::uint32_t pointer = c.mem_r32(kListBlocks + entry * 4u);
    for (std::uint32_t index = 0; index < model.count; ++index) {
      if (model.block(c, index) == pointer) {
        listed[index] = true;
        break;
      }
    }
  }
  return listed;
}

std::uint32_t longestRun(const std::array<bool, 256> &listed, std::uint32_t count) {
  std::uint32_t longest = 0;
  std::uint32_t run = 0;
  for (std::uint32_t index = 0; index < count; ++index) {
    run = listed[index] ? run + 1u : 0u;
    longest = std::max(longest, run);
  }
  return longest;
}

std::uint32_t blocksFor(std::uint32_t run, int margin) {
  return margin <= 0 ? 0u : (run * static_cast<std::uint32_t>(margin) + kPictureColumns - 1u) / kPictureColumns;
}

void widenList(Core &c) {
  const std::uint32_t base = c.mem_r32(kModelPointer);
  if (psx::present::frameWindows(c).view.total() == 0 || base == 0u || c.mem_r8(kListCount) == 0u) {
    return;
  }
  context(c).roomView.measure(c, base);
  const psx::present::HorizontalMargins edges = psx::present::frameWindows(c).drawn;
  const Model room{.base = base, .count = c.mem_r8(base)};
  const std::array<bool, 256> listed = listedBlocks(c, room);
  const std::uint32_t run = longestRun(listed, room.count);
  const std::uint32_t left = blocksFor(run, edges.left);
  const std::uint32_t right = blocksFor(run, edges.right);
  std::array<bool, 256> wanted = listed;
  for (std::uint32_t index = 0; index < room.count; ++index) {
    if (!listed[index]) {
      continue;
    }
    for (std::uint32_t step = 1; step <= left && step <= index; ++step) {
      wanted[index - step] = true;
    }
    for (std::uint32_t step = 1; step <= right && index + step < room.count; ++step) {
      wanted[index + step] = true;
    }
  }
  for (std::uint32_t index = 0; index < room.count; ++index) {
    if (wanted[index] && !listed[index] && !AreaModelList::append(c, room.block(c, index))) {
      break;
    }
  }
  context(c).areaModelEnds.list(c, base, edges);
}

void linkBlocks(Core *core) {
  Core &c = *core;
  psx::cpu::callOriginalResumingToReturn(c, "AreaModelBlocks::link", kLinkHook, c.r[kRa]);
  widenList(c);
}

} // namespace

std::uint32_t AreaModelList::block(Core &core, std::uint32_t model, std::uint32_t index) {
  return model + core.mem_r32(model + 4u + index * 4u);
}

bool AreaModelList::listed(Core &core, std::uint32_t pointer) {
  const std::uint32_t entries = core.mem_r8(kListCount);
  for (std::uint32_t entry = 0; entry < entries; ++entry) {
    if (core.mem_r32(kListBlocks + entry * 4u) == pointer) {
      return true;
    }
  }
  return false;
}

bool AreaModelList::append(Core &core, std::uint32_t pointer) {
  const std::uint32_t entries = core.mem_r8(kListCount);
  if (entries >= kListCapacity) {
    return false;
  }
  core.mem_w32(kListBlocks + entries * 4u, pointer);
  core.mem_w8(kListCount, static_cast<std::uint8_t>(entries + 1u));
  return true;
}

bool installAreaModelBlocks(const InstallOverride &install) {
  return install(kLinkHook, "AreaModelBlocks::link", linkBlocks);
}

} // namespace tomba1
