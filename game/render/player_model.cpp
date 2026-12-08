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
#include <cstring>

namespace tomba::render {
namespace {

using psx::mods::ModelMesh;
using psx::mods::ModelVertex;

constexpr std::uint32_t kTomba = player::ActorTomba::G_ADDR;
// G's render commands: their count, and the pointer array (tomba-model.md).
constexpr std::uint32_t kPartCount = 8;
constexpr std::uint32_t kPartPointers = 0xC0;
constexpr std::uint32_t kGeometry = 0x40;
constexpr std::uint32_t kCodeQuad = 0x08u << 24;   // GT4's code bit over GT3's (0x3C, 0x34)
constexpr std::uint32_t kNibbles = 0x00F0F0F0u;    // the colour channels' high nibbles
constexpr std::uint32_t kOtBytes = OrderingTable::kBucketCount * 4u;
// The host copies a part's records run under: the scratchpad the bodies stage through, the stack frame they spill to.
constexpr std::uint32_t kScratchpad = 0x1F800000u;
constexpr std::uint32_t kScratchpadBytes = 0x400u;
constexpr std::uint32_t kStackBelow = 0x100u;
constexpr std::uint32_t kStackAbove = 0x40u;

std::uint32_t partCommand(const psx::present::EmitMemory &memory, std::uint32_t part) {
  return memory.mem_r32(kTomba + kPartPointers + (part * 4u));
}

// A record's corner colours: GT3 corner 0 whole in word 0, corners 1 and 2 the high and low nibbles of word 1; GT4
// corners 0 and 1 the nibbles of word 0, corners 2 and 3 those of word 1.
std::array<std::uint32_t, 4> cornerColours(std::uint32_t word0, std::uint32_t word1, bool quad) {
  if (quad) {
    return {word0 & kNibbles, (word0 << 4) & kNibbles, word1 & kNibbles, (word1 << 4) & kNibbles};
  }
  return {word0 & 0x00FFFFFFu, word1 & kNibbles, (word1 << 4) & kNibbles, 0u};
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
  vertex.texel = {static_cast<float>(memory.mem_r8(record + at.uv)), static_cast<float>(memory.mem_r8(record + at.uv + 1))};
  vertex.colour = {static_cast<std::uint8_t>(colour), static_cast<std::uint8_t>(colour >> 8),
                   static_cast<std::uint8_t>(colour >> 16)};
  vertex.record = index;
  return vertex;
}

std::uint8_t nibble(std::uint8_t channel) {
  return static_cast<std::uint8_t>(std::min(15, (channel + 8) >> 4));
}

template <typename T> void put(std::vector<std::byte> &out, std::size_t at, T value) {
  std::memcpy(out.data() + at, &value, sizeof(T));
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
    extras = lucent::format(R"({{"block":"{:016X}","gt3":{},"gt4":{},"records":[)",
                            found->source,
                            found->gt3Count,
                            found->gt4Count);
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
      extras += lucent::format(
          "{}[{},{},{},{}]", index == 0 ? "" : ",", words[0], words[1], words[2], words[3]);
      const std::array<std::uint32_t, 4> colours = cornerColours(words[0], words[1], quad);
      const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
      for (int corner = 0; corner != shape.cornerCount; ++corner) {
        mesh.vertices.push_back(cornerVertex(memory, record, shape, corner, colours.at(static_cast<std::size_t>(corner)),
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

const PlayerModel::Part *
PlayerModel::armedFor(const psx::present::EmitMemory &memory, const ListCall &call, bool quad) const {
  if (armed_ == nullptr || memory.hosted()) {
    return nullptr;
  }
  return call.list == (quad ? armed_->block.gt4() : armed_->block.gt3()) ? armed_ : nullptr;
}

// Each triangle a GT3 record: its source record's code (as a GT3), flags, CLUT and page words, its own corners, whole
// texels and nibble colours; the texel fractions beside.
void PlayerModel::build(const psx::present::EmitMemory &memory, Part &part) {
  const ModelMesh &mesh = *part.mesh;
  const std::size_t triangles = mesh.indices.size() / 3u;
  part.records.assign(triangles * kRecordBytes, std::byte{0});
  part.fractions.assign(triangles, {});
  const std::uint32_t total = part.block.gt3Count + part.block.gt4Count;
  for (std::size_t t = 0; t != triangles; ++t) {
    const std::array<const ModelVertex *, 3> corners{&mesh.vertices[mesh.indices[(t * 3u)]],
                                                     &mesh.vertices[mesh.indices[(t * 3u) + 1u]],
                                                     &mesh.vertices[mesh.indices[(t * 3u) + 2u]]};
    const std::uint32_t index = std::min<std::uint32_t>(corners[0]->record, total - 1u);
    const bool quad = index >= part.block.gt3Count;
    const std::uint32_t source = quad ? part.block.gt4() + ((index - part.block.gt3Count) * kModelGt4.recordBytes)
                                      : part.block.gt3() + (index * kModelGt3.recordBytes);
    const std::size_t at = t * kRecordBytes;
    const auto channel = [&](int corner, int c) {
      return corners.at(static_cast<std::size_t>(corner))->colour.at(static_cast<std::size_t>(c));
    };
    std::uint32_t word0 = (memory.mem_r32(source) & 0xFF000000u & ~kCodeQuad);
    std::uint32_t word1 = memory.mem_r32(source + 4u) & 0xFF000000u;
    for (int c = 0; c != 3; ++c) {
      word0 |= static_cast<std::uint32_t>(channel(0, c)) << (8 * c);
      word1 |= static_cast<std::uint32_t>((nibble(channel(1, c)) << 4) | nibble(channel(2, c))) << (8 * c);
    }
    put(part.records, at, word0);
    put(part.records, at + 4u, word1);
    put(part.records, at + 8u, memory.mem_r32(source + 8u) & 0xFFFF0000u);
    put(part.records, at + 0xCu, memory.mem_r32(source + 0xCu) & 0xFFFF0000u);
    for (int corner = 0; corner != 3; ++corner) {
      const ModelVertex &vertex = *corners.at(static_cast<std::size_t>(corner));
      const ModelCorner &place = kModelGt3.corners.at(static_cast<std::size_t>(corner));
      for (std::size_t axis = 0; axis != 3; ++axis) {
        const std::uint32_t offset = axis == 0 ? place.x : axis == 1 ? place.y : place.z;
        put(part.records, at + offset, static_cast<std::int16_t>(std::lround(vertex.position.at(axis))));
      }
      for (std::size_t axis = 0; axis != 2; ++axis) {
        const float texel = std::clamp(vertex.texel.at(axis), 0.0f, 255.0f);
        const float whole = std::floor(texel);
        put(part.records, at + place.uv + axis, static_cast<std::uint8_t>(whole));
        part.fractions[t].at((static_cast<std::size_t>(corner) * 2u) + axis) = texel - whole;
      }
    }
  }
}

psx::present::EmitMemory PlayerModel::begin(Core &core, const Part &part, const ListCall &call) {
  host_.clear();
  host_.provide(call.list, part.records);
  host_.provide(kScratchpad, std::as_bytes(std::span(core.scratch, kScratchpadBytes)));
  std::vector<std::byte> stack(kStackBelow + kStackAbove);
  for (std::uint32_t at = 0; at != stack.size(); ++at) {
    stack[at] = static_cast<std::byte>(core.mem_r8(call.sp - kStackBelow + at));
  }
  host_.provide(call.sp - kStackBelow, stack);
  host_.zero(PacketPool::kCursor, 4u);
  host_.zero(PacketPool::kBase, static_cast<std::uint32_t>(part.records.size() / kRecordBytes) * kPacketBytes);
  host_.zero(call.ot, kOtBytes);
  gte_ = core.gte().saveRaw();
  return {core, host_};
}

ListCall PlayerModel::recordCall(std::uint32_t record, const ListCall &call) {
  // Record i's packet, if any, lands at its own place in the pool, so the chains name their records.
  const std::uint32_t packet = PacketPool::kBase + (record * kPacketBytes);
  host_.write(PacketPool::kCursor, &packet, sizeof packet);
  ListCall one = call;
  one.list = call.list + (record * kRecordBytes);
  one.count = 1;
  return one;
}

void PlayerModel::collect(Core &core, const Part &part, const ListCall &call) {
  core.gte().restoreRaw(gte_);
  const std::span<const std::byte> table = host_.view(call.ot, kOtBytes);
  const std::uint32_t site = core.active_native_address;
  for (std::uint32_t bucket = 0; bucket != OrderingTable::kBucketCount; ++bucket) {
    std::uint32_t head = 0;
    std::memcpy(&head, table.data() + (bucket * 4u), sizeof head);
    while ((head & 0xFFFFFFu) != 0u) {
      const std::uint32_t packet = 0x80000000u | (head & 0xFFFFFFu);
      const std::uint32_t record = (packet - PacketPool::kBase) / kPacketBytes;
      Packet out{.order = linked_ + record, .ot = call.ot, .bucket = bucket, .site = site};
      std::uint32_t tag = 0;
      host_.read(packet, &tag, sizeof tag);
      host_.read(packet + 4u, out.words.data(), kPacketWords * 4u);
      host_.readPlaces(packet + 4u, out.places);
      // The packet's vertex words (SXY0, SXY1, SXY2) carry their corners' texel fractions.
      for (std::size_t corner = 0; corner != 3; ++corner) {
        psx::gte::WordPlace &place = out.places.at((corner * 3u) + 1u);
        const std::array<float, 6> &fraction = part.fractions.at(record);
        if (place) {
          place->u = fraction.at(corner * 2u);
          place->v = fraction.at((corner * 2u) + 1u);
        }
      }
      packets_.push_back(out);
      head = tag;
    }
  }
  linked_ += static_cast<std::uint32_t>(part.records.size() / kRecordBytes);
}

void PlayerModel::flush(Core &core) {
  armed_ = nullptr;
  if (packets_.empty()) {
    linked_ = 0;
    return;
  }
  // A packet inserted at a bucket draws after those inserted before it there; the guest draws its latest link first.
  std::sort(packets_.begin(), packets_.end(), [](const Packet &a, const Packet &b) {
    return a.order > b.order;
  });
  for (const Packet &packet : packets_) {
    const OrderingTable table(core, packet.ot);
    core.hostPackets.insertAfter(core,
                                 table.slot(OrderingTable::kFarthestBucket),
                                 table.slot(packet.bucket),
                                 {std::span(packet.words), std::span(packet.places)},
                                 packet.site);
  }
  packets_.clear();
  linked_ = 0;
}

} // namespace tomba::render
