// game/render/better_fire.cpp — BetterFire. See better_fire.h.
#include "better_fire.h"

#include "core.h"
#include "entry/session.h"
#include "frame/image_residency.h"
#include "fx_sprite_publish.h"
#include "gp0_primitive_decode.h"
#include "guest_ordering_table.h"
#include "packed_mesh.h"
#include "replay_frame.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace tomba::render {
namespace {

// tomba2-decomp docs/notes/fire.md: A01's flame kinds 0x201-0x203 (FUN_80028E10's table 0x8013882C).
constexpr std::uint32_t kFlameUpdate = 0x8012E1B4u;
constexpr std::uint32_t kFlameDraw = 0x800286CCu;

// Effect node fields.
constexpr std::uint32_t kState = 0x04;  // u8: 1 burning, 2 dying (the height shrinks to 0x60), 3 freed
constexpr std::uint32_t kUpdate = 0x1C; // u32 the node's update routine
constexpr std::uint32_t kScales = 0x34; // u16 width scale, u16 height scale (0x100 is the frame as drawn)
constexpr std::uint32_t kFrames = 0x50; // u32 the frame table
constexpr std::uint8_t kBurning = 1;

// Ticks one interval spans at most (ReplayClock's bound): two fields for each in-between and its own frame.
constexpr std::uint16_t kLongestStep = 2u * (psx::present::ReplayFrame::kMaxInBetweens + 1);

// The flipbook runs a quarter tick behind the guest's, so a real present and an in-between each mix two frames
// three to one: neither is ever one sharp frame while the other is a blend.
constexpr float kPhaseLag = 0.25f;
// Each share of a 5-bit texel truncates; one step more per share keeps the pair's sum the original's.
constexpr std::uint32_t kShareCarry = 1;
constexpr std::uint32_t kFullShade = 0x40;

// Packet words after the tag: colour, vertex and UV per corner.
constexpr std::size_t kGt4Words = 12;
constexpr std::size_t wordOf(std::uint32_t packetOffset) {
  return (packetOffset - 4u) / 4u;
}

// Embers: the most a flame takes, and the native pixels of flame width each needs.
constexpr int kMostEmbers = 12;
constexpr float kPixelsPerEmber = 4.0f;
// An ember is the flame's own frame, small: its half width and half height in the frame's own units (its corner
// bytes, scaled as the guest scales them).
constexpr float kEmberHalfWidth = 5.0f;
constexpr float kEmberHalfHeight = 6.0f;
// Where an ember starts, between these shares of the flame's height above the anchor, and how far it rises.
constexpr float kEmberLowest = 0.5f;
constexpr float kEmberHighest = 0.9f;
constexpr float kEmberRise = 1.0f;
// An ember's brightest shade: brighter than the flame's own 0x40, as a spark is.
constexpr float kEmberShade = 96.0f;
// Life in frame ticks (fields), and the share of it an ember takes to show and to fade.
constexpr float kShortestLife = 24.0f;
constexpr float kLifeSpread = 16.0f;
constexpr float kFadeIn = 0.15f;

std::uint32_t scaleShade(std::uint32_t word, std::uint32_t share) {
  std::uint32_t out = word & 0xFF000000u;
  for (std::uint32_t shift = 0; shift < 24u; shift += 8u) {
    const std::uint32_t channel = (word >> shift) & 0xFFu;
    out |= std::min<std::uint32_t>((channel * share) / kFullShade, 0xFFu) << shift;
  }
  return out;
}

std::uint32_t mix(std::uint32_t a, std::uint32_t b) {
  a ^= b + 0x9E3779B9u + (a << 6) + (a >> 2);
  a ^= a >> 16;
  a *= 0x7FEB352Du;
  a ^= a >> 15;
  a *= 0x846CA68Bu;
  a ^= a >> 16;
  return a;
}

float unit(std::uint32_t hash) {
  return static_cast<float>(hash >> 8) / static_cast<float>(1u << 24);
}

bool isFlame(const psx::present::EmitMemory &memory, std::uint32_t node, std::uint32_t records) {
  return memory.mem_r32(node + kUpdate) == kFlameUpdate && imageHolds(memory.core(), kFlameUpdate, "A01") &&
         PackedRecord::count(memory, records) == 1u;
}

} // namespace

const BetterFire::Notes *BetterFire::earlierNotes(std::uint16_t tick) const {
  if (!notingTick_) {
    return nullptr;
  }
  if (tick == *notingTick_) {
    return &previous_;
  }
  return static_cast<std::uint16_t>(tick - *notingTick_) <= kLongestStep ? &noting_ : nullptr;
}

std::optional<BetterFire::Flame>
BetterFire::flame(const psx::present::EmitMemory &memory, std::uint32_t node, std::uint32_t records) {
  if (memory.hosted() || !isFlame(memory, node, records)) {
    return std::nullopt;
  }
  Core &core = memory.core();
  const std::optional<float> t = sessionOf(&core).drawReplay.frame().replaying();
  const std::uint16_t tick = memory.mem_r16(kFrameTick);
  if (!t && notingTick_ != tick) {
    const bool follows = notingTick_ && static_cast<std::uint16_t>(tick - *notingTick_) <= kLongestStep;
    previous_.swap(noting_);
    if (!follows) {
      previous_.clear();
    }
    noting_.clear();
    notingTick_ = tick;
  }
  const Note now{.update = kFlameUpdate,
                 .table = memory.mem_r32(node + kFrames),
                 .records = records,
                 .yScale = static_cast<std::int32_t>(memory.mem_r32(node + kScales) >> 16),
                 .firstTick = tick};
  Flame flame{.node = node,
              .records = records,
              .earlier = std::nullopt,
              .weight = 1.0f,
              .yScale = now.yScale,
              .firstTick = std::nullopt};
  const Notes *notes = earlierNotes(tick);
  const auto found = notes != nullptr ? notes->find(node) : Notes::const_iterator{};
  if (notes != nullptr && found != notes->end() && found->second.update == now.update &&
      found->second.table == now.table) {
    const Note &earlier = found->second;
    flame.firstTick = earlier.firstTick;
    if (earlier.records != records) {
      flame.earlier = earlier.records;
      flame.weight = t ? std::clamp(*t - kPhaseLag, 0.0f, 1.0f) : 1.0f - kPhaseLag;
    }
    if (t) {
      flame.yScale = static_cast<std::int32_t>(
          std::lround(static_cast<float>(earlier.yScale) + static_cast<float>(now.yScale - earlier.yScale) * *t));
    }
  }
  if (!t) {
    Note noted = now;
    if (flame.firstTick) {
      noted.firstTick = *flame.firstTick;
    }
    noting_[node] = noted;
  }
  return flame;
}

void BetterFire::dress(const psx::present::EmitMemory &memory,
                       const Flame &flame,
                       std::uint32_t packet,
                       std::uint32_t ot,
                       std::int32_t scaleX) {
  Core &core = memory.core();
  const std::uint32_t root = OrderingTable(memory, ot).slot(OrderingTable::kFarthestBucket);
  // The colour the guest shaded the flame with, before its share.
  const std::uint32_t shade = memory.mem_r32(packet + PackedRecord::kPacketColour[1]) & 0x00FFFFFFu;
  if (flame.earlier) {
    const auto share = static_cast<std::uint32_t>(std::lround(flame.weight * static_cast<float>(kFullShade)));
    psx::gpu::PacketBuffer<kGt4Words> earlier;
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      const std::uint32_t colourAt = packet + PackedRecord::kPacketColour[corner];
      const std::uint32_t colour = memory.mem_r32(colourAt);
      memory.mem_w32(colourAt, scaleShade(colour, share + kShareCarry));
      earlier.store(wordOf(PackedRecord::kPacketColour[corner]), scaleShade(colour, kFullShade - share + kShareCarry));
      earlier.storeVertex(wordOf(PackedRecord::kPacketScreen[corner]),
                          memory.loadVertex(packet + PackedRecord::kPacketScreen[corner]));
      earlier.store(
          wordOf(PackedRecord::kPacketUv[corner]),
          PackedRecord::uvWord(memory, {.record = *flame.earlier, .packet = 0, .corner = corner, .clutRows = 0}));
    }
    core.hostPackets.insertAfter(core, root, packet, earlier.view(), kFlameDraw);
  }
  embers(memory, flame, {.root = root, .packet = packet, .shade = shade, .scaleX = scaleX});
}

void BetterFire::embers(const psx::present::EmitMemory &memory, const Flame &flame, const Embers &embers) {
  const auto [root, packet, shade, scaleX] = embers;
  Core &core = memory.core();
  const double ticks = clock_.ticks(core);
  if (!flame.firstTick || memory.mem_r8(flame.node + kState) != kBurning) {
    return;
  }
  // The frame's extent in its own units: the record's corner bytes (x at +0x1C/+0x1D, y at +0x1E/+0x22).
  const float left = static_cast<float>(memory.mem_r8s(flame.records + 0x1Cu));
  const float right = static_cast<float>(memory.mem_r8s(flame.records + 0x1Du));
  const float top = static_cast<float>(memory.mem_r8s(flame.records + 0x1Eu));
  // Pixels per unit, as the guest's (offset * scale) >> 16 places a corner.
  const float unitPixels = static_cast<float>(scaleX) / 65536.0f;
  const int count = std::min(kMostEmbers, static_cast<int>((right - left) * unitPixels / kPixelsPerEmber));
  if (count <= 0) {
    return;
  }
  const float heightScale = static_cast<float>(flame.yScale) / 256.0f;
  const psx::gte::ProjectedVertex anchor = memory.loadVertex(fxpublish::kScreenXY);
  // The frame's UV words, CLUT and page with them, and the colour the flame is shaded with.
  std::array<std::uint32_t, 4> texels{};
  for (std::uint32_t corner = 0; corner < 4u; ++corner) {
    texels[corner] =
        PackedRecord::uvWord(memory, {.record = flame.records, .packet = 0, .corner = corner, .clutRows = 0});
  }
  const std::uint32_t code = memory.mem_r32(packet + PackedRecord::kPacketColour[0]) & 0xFF000000u;
  const std::uint32_t seed = mix(flame.node, memory.mem_r32(flame.node + kFrames));
  for (int index = 0; index < count; ++index) {
    const std::uint32_t hash = mix(seed, static_cast<std::uint32_t>(index));
    const float life = kShortestLife + (kLifeSpread * unit(mix(hash, 1u)));
    const double shifted = ticks + (static_cast<double>(unit(hash)) * life);
    const double cycle = std::floor(shifted / life);
    const auto age = static_cast<float>(shifted - (cycle * life));
    // Born after the flame was first drawn, so none appears mid-flight when it lights.
    const auto born = static_cast<std::uint16_t>(static_cast<std::int64_t>(std::floor(ticks - age)));
    if (static_cast<std::int16_t>(born - *flame.firstTick) < 0) {
      continue;
    }
    const float u = age / life;
    // Each cycle of an ember starts from its own place.
    const std::uint32_t path = mix(hash, static_cast<std::uint32_t>(static_cast<std::int64_t>(cycle)));
    const float startX = (unit(path) - 0.5f) * (right - left) * 0.6f;
    const float startY = top * heightScale * (kEmberLowest + ((kEmberHighest - kEmberLowest) * unit(mix(path, 2u))));
    const float sway = 4.0f + (6.0f * unit(mix(path, 3u)));
    const float turn = 2.0f * std::numbers::pi_v<float> * (u * (0.8f + unit(mix(path, 4u))) + unit(mix(path, 5u)));
    const float x = startX + (sway * std::sin(turn));
    const float y = startY + (top * heightScale * kEmberRise * u);
    const float size = 1.0f - (0.6f * u);
    const float fade = std::min(u / kFadeIn, 1.0f) * (1.0f - u);
    const auto share = static_cast<std::uint32_t>(std::lround(fade * kEmberShade));
    if (share == 0u) {
      continue;
    }
    psx::gpu::PacketBuffer<kGt4Words> ember;
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      const float cx = (corner & 1u) != 0u ? 1.0f : -1.0f;
      const float cy = (corner & 2u) != 0u ? 1.0f : -1.0f;
      GtePlace place = anchor.place();
      place.x += (x + (cx * size * kEmberHalfWidth)) * unitPixels;
      place.y += (y + (cy * size * kEmberHalfHeight)) * unitPixels;
      ember.store(wordOf(PackedRecord::kPacketColour[corner]), scaleShade(shade, share) | (corner == 0u ? code : 0u));
      ember.storeVertex(wordOf(PackedRecord::kPacketScreen[corner]), psx::gte::ProjectedVertex::nearest(place));
      ember.store(wordOf(PackedRecord::kPacketUv[corner]), texels[corner]);
    }
    core.hostPackets.insertAfter(core, root, packet, ember.view(), kFlameDraw);
  }
}

} // namespace tomba::render
