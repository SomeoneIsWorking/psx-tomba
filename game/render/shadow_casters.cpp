// game/render/shadow_casters.cpp — ShadowCasters, see shadow_casters.h.
#include "render/shadow_casters.h"

#include "core.h"
#include "render/model_packet.h"
#include "world/ground_map.h"

#include <array>
#include <vector>

namespace tomba::render {
namespace {

// A model block's header (FUN_80146478): GT3 count in the low half of its first word, GT4 in the high half; the GT3
// records start 16 bytes in, the GT4 records follow them.
constexpr std::uint32_t kBlockHeader = 0x10u;
constexpr std::uint32_t kGeometry = 0x40u;
constexpr float kRotationOne = 4096.0F;
// The code byte's semi-transparency bit; such records cast nothing.
constexpr std::uint8_t kSemiTransparent = 0x02u;

using Corners = std::vector<std::array<float, 3>>;

// `record`'s triangles appended to `corners` unless it is semi-transparent: a GT4 as 0-1-2 and 1-3-2.
void addRecord(Core &core, std::uint32_t record, const ModelShape &shape, Corners &corners) {
  if ((core.mem_r8(record + 3u) & kSemiTransparent) != 0u) {
    return;
  }
  std::array<std::array<float, 3>, 4> at{};
  for (int corner = 0; corner != shape.cornerCount; ++corner) {
    const ModelCorner &offsets = shape.corners.at(corner);
    at.at(corner) = {static_cast<float>(core.mem_r16s(record + offsets.x)),
                     static_cast<float>(core.mem_r16s(record + offsets.y)),
                     static_cast<float>(core.mem_r16s(record + offsets.z))};
  }
  corners.insert(corners.end(), {at[0], at[1], at[2]});
  if (shape.cornerCount == 4) {
    corners.insert(corners.end(), {at[1], at[3], at[2]});
  }
}

// `visit(record, shape)` for each of a model block's records.
template <typename Visit> void forEachBlockRecord(Core &core, std::uint32_t block, Visit visit) {
  const std::uint32_t counts = core.mem_r32(block);
  std::uint32_t record = block + kBlockHeader;
  for (std::uint32_t n = 0; n != (counts & 0xFFFFu); ++n, record += kModelGt3.recordBytes) {
    visit(record, kModelGt3);
  }
  for (std::uint32_t n = 0; n != (counts >> 16u); ++n, record += kModelGt4.recordBytes) {
    visit(record, kModelGt4);
  }
}

// FNV-1a over the block's counts and each record's code byte and corners.
std::uint64_t blockGeometry(Core &core, std::uint32_t block) {
  std::uint64_t hash = 0xCBF29CE484222325ull;
  const auto mix = [&hash](std::uint32_t value) {
    hash = (hash ^ value) * 0x100000001B3ull;
  };
  mix(core.mem_r32(block));
  forEachBlockRecord(core, block, [&](std::uint32_t record, const ModelShape &shape) {
    mix(core.mem_r8(record + 3u));
    for (int corner = 0; corner != shape.cornerCount; ++corner) {
      const ModelCorner &offsets = shape.corners.at(corner);
      mix(core.mem_r16(record + offsets.x) | (static_cast<std::uint32_t>(core.mem_r16(record + offsets.y)) << 16u));
      mix(core.mem_r16(record + offsets.z));
    }
  });
  return hash;
}

// Which draw a render node goes to: its type (+0xB, the walks' table index) and its own draw function (+0x18).
std::uint64_t nodeKind(Core &core, std::uint32_t node) {
  return (static_cast<std::uint64_t>(core.mem_r8(node + 0xBu)) << 32u) | core.mem_r32(node + 0x18u);
}

} // namespace

std::shared_ptr<const psx::present::ShadowMesh> ShadowCasters::world(Core &core) {
  if (!world_) {
    auto mesh = std::make_shared<psx::present::ShadowMesh>();
    GroundMap::forEachRecord(core, [&](std::uint32_t record, const ModelShape &shape) {
      addRecord(core, record, shape, mesh->corners);
    });
    world_ = std::move(mesh);
  }
  return world_;
}

void ShadowCasters::forgetArea() {
  world_.reset();
  blocks_.clear();
  recordKinds_.clear();
}

void ShadowCasters::place(Core &core, std::uint32_t record) {
  if (!core.shadowScenes.current()) {
    return;
  }
  if (auto placed = placement(core, record)) {
    core.shadowScenes.place(std::move(*placed));
  }
}

void ShadowCasters::drawnByRecords(Core &core, std::uint32_t node) {
  recordKinds_.insert(nodeKind(core, node));
}

void ShadowCasters::addOutsideView(Core &core,
                                   std::span<const std::uint32_t> nodes,
                                   std::vector<psx::present::ShadowPlacement> &placed) {
  std::unordered_set<std::uint32_t> taken;
  for (const std::uint32_t node : nodes) {
    if (core.mem_r8(node + 1u) != 0u || !recordKinds_.contains(nodeKind(core, node)) || !taken.insert(node).second) {
      continue;
    }
    const std::uint32_t count = core.mem_r8(node + 9u) != 0u ? core.mem_r8(node + 8u) : 0u;
    for (std::uint32_t i = 0; i != count; ++i) {
      const std::uint32_t record = core.mem_r32(node + 0xC0u + (i * 4u));
      if (record == 0u || core.mem_r32(record + kGeometry) == 0u) {
        continue;
      }
      if (auto cast = placement(core, record)) {
        placed.push_back(std::move(*cast));
      }
    }
  }
}

std::optional<psx::present::ShadowPlacement> ShadowCasters::placement(Core &core, std::uint32_t record) {
  const std::uint32_t block = core.mem_r32(record + kGeometry);
  const std::uint64_t geometry = blockGeometry(core, block);
  Block &known = blocks_[block];
  if (!known.mesh || known.geometry != geometry) {
    auto mesh = std::make_shared<psx::present::ShadowMesh>();
    forEachBlockRecord(core, block, [&](std::uint32_t at, const ModelShape &shape) {
      addRecord(core, at, shape, mesh->corners);
    });
    known = {.geometry = geometry, .mesh = std::move(mesh)};
  }
  if (known.mesh->corners.empty()) {
    return std::nullopt;
  }
  psx::present::ShadowPlacement at{.mesh = known.mesh};
  for (std::uint32_t r = 0; r != 3; ++r) {
    for (std::uint32_t c = 0; c != 3; ++c) {
      at.rotation.at((r * 3) + c) =
          static_cast<float>(core.mem_r16s(record + 0x18u + (r * 6u) + (c * 2u))) / kRotationOne;
    }
    at.translation.at(r) = static_cast<float>(core.mem_r16s(record + 0x2Cu + (r * 4u)));
  }
  return at;
}

} // namespace tomba::render
