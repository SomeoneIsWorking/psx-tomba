// game/render/player_model.cpp — PlayerModelSlots and PlayerModel. See player_model.h.
#include "player_model.h"

#include "content_hash.h"
#include "game.h"
#include "guest_ordering_table.h"
#include "model_packet.h"
#include "player/actor_tomba.h"

#include <lucent/log.h>

#include <algorithm>
#include <cmath>
#include <map>

namespace tomba::render {
namespace {

using psx::mods::ModelMesh;
using psx::mods::ModelVertex;

constexpr std::uint32_t kTomba = player::ActorTomba::G_ADDR;
// G's render commands: their count, and the pointer array (tomba-model.md).
constexpr std::uint32_t kPartCount = 8;
constexpr std::uint32_t kPartPointers = 0xC0;
constexpr std::uint32_t kGeometry = 0x40;
constexpr std::uint32_t kCodeQuad = 0x08u << 24; // GT4's code bit over GT3's (0x3C, 0x34)

std::uint32_t partCommand(const psx::present::EmitMemory &memory, std::uint32_t part) {
  return memory.mem_r32(kTomba + kPartPointers + (part * 4u));
}

// A record's corner colours: GT3 corner 0 whole in word 0, corners 1 and 2 the high and low nibbles of word 1; GT4
// corners 0 and 1 the nibbles of word 0, corners 2 and 3 those of word 1.
std::array<std::uint32_t, 4> cornerColours(std::uint32_t word0, std::uint32_t word1, bool quad) {
  if (quad) {
    return {word0 & kColourMask, (word0 << 4) & kColourMask, word1 & kColourMask, (word1 << 4) & kColourMask};
  }
  return {word0 & 0x00FFFFFFu, word1 & kColourMask, (word1 << 4) & kColourMask, 0u};
}

ModelVertex cornerVertex(const psx::present::EmitMemory &memory,
                         std::uint32_t record,
                         const ModelShape &shape,
                         int corner,
                         std::uint32_t colour,
                         std::uint16_t index) {
  const ModelCorner &at = shape.corners.at(static_cast<std::size_t>(corner));
  ModelVertex vertex;
  vertex.position = {static_cast<float>(memory.mem_r16s(record + at.x)),
                     static_cast<float>(memory.mem_r16s(record + at.y)),
                     static_cast<float>(memory.mem_r16s(record + at.z))};
  vertex.texel = {static_cast<float>(memory.mem_r8(record + at.uv)),
                  static_cast<float>(memory.mem_r8(record + at.uv + 1))};
  vertex.colour = {static_cast<std::uint8_t>(colour),
                   static_cast<std::uint8_t>(colour >> 8),
                   static_cast<std::uint8_t>(colour >> 16)};
  vertex.record = index;
  return vertex;
}

} // namespace

std::uint32_t PlayerModelSlots::Block::gt4() const {
  return gt3() + (gt3Count * kModelGt3.recordBytes);
}

std::uint32_t PlayerModelSlots::Block::bytes() const {
  return kHeaderBytes + (gt3Count * kModelGt3.recordBytes) + (gt4Count * kModelGt4.recordBytes);
}

std::optional<PlayerModelSlots::Block> PlayerModelSlots::block(const psx::present::EmitMemory &memory,
                                                               std::uint32_t cmd) {
  const std::uint32_t address = cmd != 0u ? memory.mem_r32(cmd + kGeometry) : 0u;
  if (address == 0u) {
    return std::nullopt;
  }
  const std::uint32_t counts = memory.mem_r32(address);
  Block block{.address = address, .gt3Count = counts & 0xFFu, .gt4Count = (counts >> 16) & 0xFFu, .source = 0};
  psx::platform::ContentHash hash;
  for (std::uint32_t at = 0; at < block.bytes(); at += 4u) {
    const std::uint32_t word = memory.mem_r32(address + at);
    hash.add(std::span(reinterpret_cast<const std::uint8_t *>(&word), sizeof word));
  }
  block.source = hash.value();
  return block;
}

std::string PlayerModelSlots::slotName(std::uint32_t part) {
  return lucent::format("tomba/part{:02}", part);
}

std::vector<psx::mods::ModelSlots::Slot> PlayerModelSlots::slots(Core &core) const {
  const psx::present::EmitMemory memory(core);
  std::vector<Slot> out;
  const std::uint32_t parts = memory.mem_r8(kTomba + kPartCount);
  for (std::uint32_t part = 0; part != parts; ++part) {
    if (const std::optional<Block> found = block(memory, partCommand(memory, part))) {
      out.push_back({slotName(part), found->source, found->gt3Count + (2u * found->gt4Count)});
    }
  }
  return out;
}

std::optional<ModelMesh> PlayerModelSlots::exportSlot(Core &core, std::string_view slot, std::string &extras) const {
  const psx::present::EmitMemory memory(core);
  const std::uint32_t parts = memory.mem_r8(kTomba + kPartCount);
  for (std::uint32_t part = 0; part != parts; ++part) {
    if (slotName(part) != slot) {
      continue;
    }
    const std::optional<Block> found = block(memory, partCommand(memory, part));
    if (!found) {
      return std::nullopt;
    }
    ModelMesh mesh;
    extras = lucent::format(
        R"({{"block":"{:016X}","gt3":{},"gt4":{},"records":[)", found->source, found->gt3Count, found->gt4Count);
    const std::uint32_t total = found->gt3Count + found->gt4Count;
    for (std::uint32_t index = 0; index != total; ++index) {
      const bool quad = index >= found->gt3Count;
      const ModelShape &shape = quad ? kModelGt4 : kModelGt3;
      const std::uint32_t record = quad ? found->gt4() + ((index - found->gt3Count) * shape.recordBytes)
                                        : found->gt3() + (index * shape.recordBytes);
      std::array<std::uint32_t, 4> words{};
      for (std::uint32_t w = 0; w != 4u; ++w) {
        words.at(w) = memory.mem_r32(record + (w * 4u));
      }
      extras += lucent::format("{}[{},{},{},{}]", index == 0 ? "" : ",", words[0], words[1], words[2], words[3]);
      const std::array<std::uint32_t, 4> colours = cornerColours(words[0], words[1], quad);
      const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
      for (int corner = 0; corner != shape.cornerCount; ++corner) {
        mesh.vertices.push_back(cornerVertex(memory,
                                             record,
                                             shape,
                                             corner,
                                             colours.at(static_cast<std::size_t>(corner)),
                                             static_cast<std::uint16_t>(index)));
      }
      // A quad draws as (0, 1, 2) and (1, 3, 2), one winding.
      mesh.indices.insert(mesh.indices.end(), {first, first + 1u, first + 2u});
      if (quad) {
        mesh.indices.insert(mesh.indices.end(), {first + 1u, first + 3u, first + 2u});
      }
    }
    extras += "]}";
    return mesh;
  }
  return std::nullopt;
}

void PlayerModel::arm(Core &core, std::uint32_t node, std::uint32_t part) {
  armed_ = nullptr;
  if (node != kTomba) {
    return;
  }
  const psx::present::EmitMemory memory(core);
  const std::optional<PlayerModelSlots::Block> block = PlayerModelSlots::block(memory, partCommand(memory, part));
  if (!block) {
    return;
  }
  const psx::mods::VisualPack &pack = core.game->visualPack;
  const ModelMesh *mesh = pack.model(PlayerModelSlots::slotName(part), block->source);
  if (mesh == nullptr) {
    return;
  }
  if (parts_.size() <= part) {
    parts_.resize(part + 1u);
  }
  Part &entry = parts_[part];
  if (entry.mesh != mesh || entry.generation != pack.generation() || entry.block.source != block->source ||
      entry.block.address != block->address) {
    entry.block = *block;
    entry.mesh = mesh;
    entry.generation = pack.generation();
    build(memory, entry);
  }
  armed_ = &entry;
}

const PlayerModel::Part *PlayerModel::armedFor(const ListCall &call, bool quad) const {
  if (armed_ == nullptr) {
    return nullptr;
  }
  return call.list == (quad ? armed_->block.gt4() : armed_->block.gt3()) ? armed_ : nullptr;
}

// Each triangle: its source record's command (as a GT3), flags, CLUT and page; its corners' points, whole texels and
// fractions, and colours.
void PlayerModel::build(const psx::present::EmitMemory &memory, Part &part) {
  const ModelMesh &mesh = *part.mesh;
  part.points.clear();
  part.triangles.clear();
  std::map<std::array<std::int16_t, 3>, std::uint16_t> distinct;
  std::vector<std::uint16_t> pointOf(mesh.vertices.size());
  for (std::size_t i = 0; i != mesh.vertices.size(); ++i) {
    std::array<std::int16_t, 3> point{};
    for (std::size_t axis = 0; axis != 3; ++axis) {
      point.at(axis) = static_cast<std::int16_t>(std::lround(mesh.vertices[i].position.at(axis)));
    }
    const auto [at, added] = distinct.try_emplace(point, static_cast<std::uint16_t>(part.points.size()));
    if (added) {
      part.points.push_back(point);
    }
    pointOf[i] = at->second;
  }
  const std::uint32_t total = part.block.gt3Count + part.block.gt4Count;
  for (std::size_t t = 0; t != mesh.indices.size() / 3u; ++t) {
    const std::array<std::uint32_t, 3> corners{
        mesh.indices[t * 3u], mesh.indices[(t * 3u) + 1u], mesh.indices[(t * 3u) + 2u]};
    const std::uint32_t index = std::min<std::uint32_t>(mesh.vertices[corners[0]].record, total - 1u);
    const bool quad = index >= part.block.gt3Count;
    const std::uint32_t source = quad ? part.block.gt4() + ((index - part.block.gt3Count) * kModelGt4.recordBytes)
                                      : part.block.gt3() + (index * kModelGt3.recordBytes);
    Triangle triangle{.source = {.record = source,
                                 .quad = quad,
                                 .code = (memory.mem_r32(source) >> 24) & ~(kCodeQuad >> 24),
                                 .flags = memory.mem_r32(source + 4u) >> 24,
                                 .clut = static_cast<std::uint16_t>(memory.mem_r32(source + 8u) >> 16),
                                 .page = static_cast<std::uint16_t>(memory.mem_r32(source + 0xCu) >> 16)},
                      .points = {},
                      .colours = {},
                      .uvs = {},
                      .fractions = {}};
    for (std::size_t corner = 0; corner != 3; ++corner) {
      const ModelVertex &vertex = mesh.vertices[corners.at(corner)];
      triangle.points.at(corner) = pointOf[corners.at(corner)];
      triangle.colours.at(corner) = vertex.colour[0] | (static_cast<std::uint32_t>(vertex.colour[1]) << 8) |
                                    (static_cast<std::uint32_t>(vertex.colour[2]) << 16);
      std::array<std::uint8_t, 2> whole{};
      for (std::size_t axis = 0; axis != 2; ++axis) {
        const float texel = std::clamp(vertex.texel.at(axis), 0.0f, 255.0f);
        whole.at(axis) = static_cast<std::uint8_t>(std::floor(texel));
        triangle.fractions.at((corner * 2u) + axis) = texel - static_cast<float>(whole.at(axis));
      }
      triangle.uvs.at(corner) = static_cast<std::uint16_t>(whole[0] | (whole[1] << 8));
    }
    part.triangles.push_back(triangle);
  }
}

void PlayerModel::project(Core &core, const Part &part) {
  gte_ = core.gte().saveRaw();
  projected_.resize(part.points.size());
  for (std::size_t i = 0; i != part.points.size(); ++i) {
    projected_[i] = core.gte().projectCorner(part.points[i]);
  }
}

HostRecord PlayerModel::record(const psx::present::EmitMemory &memory,
                               const Part &part,
                               const Triangle &triangle,
                               std::uint32_t site) {
  std::array<HostRecord::Corner, 3> corners{};
  for (std::size_t corner = 0; corner != 3; ++corner) {
    const std::uint16_t point = triangle.points.at(corner);
    const psx::cpu::Gte::Corner &projected = projected_[point];
    corners.at(corner) = {.vertex = projected.vertex,
                          .depth = projected.depth,
                          .flags = projected.flags,
                          .lastFlags = projected.lastFlags,
                          .point = part.points[point],
                          .colour = triangle.colours.at(corner),
                          .uv = triangle.uvs.at(corner),
                          .u = triangle.fractions.at(corner * 2u),
                          .v = triangle.fractions.at((corner * 2u) + 1u)};
  }
  return {memory, triangle.source, corners, site, packets_};
}

void PlayerModel::flush(Core &core) {
  armed_ = nullptr;
  // A packet inserted at a bucket draws after those inserted before it there; the guest draws its latest link first.
  OrderingTable table(core, 0);
  for (auto packet = packets_.rbegin(); packet != packets_.rend(); ++packet) {
    if (table.base() != packet->ot) {
      table = OrderingTable(core, packet->ot);
    }
    core.hostPackets.insertAfter(core,
                                 table.slot(OrderingTable::kFarthestBucket),
                                 table.slot(packet->bucket),
                                 {std::span(packet->words), std::span(packet->places)},
                                 packet->site);
  }
  packets_.clear();
}

} // namespace tomba::render
