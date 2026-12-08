// game/render/better_fire.cpp — BetterFire. See better_fire.h.
#include "better_fire.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "frame/image_residency.h"
#include "fx_sprite_publish.h"
#include "game.h"
#include "gp0_primitive_decode.h"
#include "gpu_device.h"
#include "guest_ordering_table.h"
#include "packed_mesh.h"
#include "replay_frame.h"
#include "vram_pixel.h"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

namespace tomba::render {
namespace {

// tomba2-decomp docs/notes/fire.md: the flames, by their update routine, its overlay and the ticks their script holds
// each frame (A01's kinds 0x201-0x203, script 0x8013881C; A06's, script 0x8014C818).
struct FlameKind {
  std::uint32_t update;
  const char *overlay;
  std::uint32_t hold;
};
constexpr std::array kFlameKinds{FlameKind{.update = 0x8012E1B4u, .overlay = "A01", .hold = 1},
                                 FlameKind{.update = 0x8013FBD0u, .overlay = "A06", .hold = 2}};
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

// Embers rise in lanes across the flame, each lane kEmberLane of the frame's own units wide (its corner bytes, scaled
// as the guest scales them), from just above the flame's quad: none overlaps the flame or another ember, so none reads
// a pixel its batch already wrote. The most a flame takes, and the native pixels of flame width a lane needs.
constexpr int kMostEmbers = 12;
constexpr float kEmberLane = 16.0f;
constexpr float kPixelsPerLane = 8.0f;
// An ember is the flame's own frame, small: its half width and half height in frame units, and its sway inside its
// lane.
constexpr float kEmberHalfWidth = 5.0f;
constexpr float kEmberHalfHeight = 6.0f;
constexpr float kEmberSway = (kEmberLane / 2.0f) - kEmberHalfWidth;
// How far an ember rises over its life, as a share of the flame's height.
constexpr float kEmberRise = 1.0f;
// Sway: the most rows a flame is cut into, halved while a row would be under kSwayRowPixels native pixels high; the
// tip's shift in frame units, the waves along the flame's height and the waves a frame tick.
constexpr int kMostSwayRows = 8;
constexpr float kSwayRowPixels = 8.0f;
constexpr float kSwayReach = 3.0f;
constexpr float kSwayWaves = 0.75f;
constexpr float kSwaySpeed = 0.06f;
// An ember's brightest shade: brighter than the flame's own 0x40, as a spark is.
constexpr float kEmberShade = 96.0f;
// Life in frame ticks (fields), and the share of it an ember takes to show and to fade.
constexpr float kShortestLife = 24.0f;
constexpr float kLifeSpread = 16.0f;
constexpr float kFadeIn = 0.15f;

// The sheet's art: atlas pixels a texel (the large flame shows about 7.5 screen pixels a texel at 4K, so a step of
// under two), and phases of the logic frame, each its own cross-fade share.
constexpr int kArtScale = 4;
constexpr int kArtPhases = 4;

using Rgb = std::array<float, 3>;

// Cubic B-spline weights of the four texels around a point `f` past the second: no overshoot, so no ringing.
std::array<float, 4> bspline(float f) {
  const float g = 1.0f - f;
  return {g * g * g / 6.0f,
          ((3.0f * f * f * f) - (6.0f * f * f) + 4.0f) / 6.0f,
          ((-3.0f * f * f * f) + (3.0f * f * f) + (3.0f * f) + 1.0f) / 6.0f,
          f * f * f / 6.0f};
}

// `texels` (`width` x `height`) at `scale` pixels a texel, its edges clamped so nothing comes from past the cell.
std::vector<Rgb> smooth(const std::vector<Rgb> &texels, int width, int height, int scale) {
  // A pixel's taps and weights repeat every texel: the first tap's offset from the texel, and the four weights.
  struct Taps {
    int first;
    std::array<float, 4> weights;
  };
  std::vector<Taps> taps(static_cast<std::size_t>(scale));
  for (int sub = 0; sub < scale; ++sub) {
    const float at = ((static_cast<float>(sub) + 0.5f) / static_cast<float>(scale)) - 0.5f;
    const float first = std::floor(at);
    taps[static_cast<std::size_t>(sub)] = {static_cast<int>(first) - 1, bspline(at - first)};
  }
  const auto along = [&taps, scale](int pixel, int size, auto read) {
    const Taps &tap = taps[static_cast<std::size_t>(pixel % scale)];
    const int first = (pixel / scale) + tap.first;
    Rgb sum{};
    for (int i = 0; i < 4; ++i) {
      const Rgb &value = read(std::clamp(first + i, 0, size - 1));
      const float weight = tap.weights[static_cast<std::size_t>(i)];
      sum[0] += weight * value[0];
      sum[1] += weight * value[1];
      sum[2] += weight * value[2];
    }
    return sum;
  };
  const int outWidth = width * scale;
  std::vector<Rgb> across(static_cast<std::size_t>(outWidth * height));
  for (int y = 0; y < height; ++y) {
    const Rgb *row = texels.data() + static_cast<std::ptrdiff_t>(y * width);
    for (int x = 0; x < outWidth; ++x) {
      across[static_cast<std::size_t>((y * outWidth) + x)] = along(x, width, [row](int u) -> const Rgb & {
        return row[u];
      });
    }
  }
  std::vector<Rgb> out(static_cast<std::size_t>(outWidth * height * scale));
  for (int y = 0; y < height * scale; ++y) {
    for (int x = 0; x < outWidth; ++x) {
      out[static_cast<std::size_t>((y * outWidth) + x)] =
          along(y, height, [&across, outWidth, x](int v) -> const Rgb & {
            return across[static_cast<std::size_t>((v * outWidth) + x)];
          });
    }
  }
  return out;
}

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

const FlameKind *flameKind(const psx::present::EmitMemory &memory, std::uint32_t node, std::uint32_t records) {
  const std::uint32_t update = memory.mem_r32(node + kUpdate);
  const auto *kind = std::ranges::find(kFlameKinds, update, &FlameKind::update);
  if (kind == kFlameKinds.end() || !imageHolds(memory.core(), update, kind->overlay) ||
      PackedRecord::count(memory, records) != 1u) {
    return nullptr;
  }
  return kind;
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
  const FlameKind *kind = memory.hosted() ? nullptr : flameKind(memory, node, records);
  if (kind == nullptr) {
    return std::nullopt;
  }
  Core &core = memory.core();
  const std::optional<float> t = sessionOf(&core).drawReplay.frame().replaying();
  const std::uint16_t tick = memory.mem_r16(kFrameTick);
  if (run_ != std::pair{tick, t}) {
    run_ = std::pair{tick, t};
    runMoment_ = t.value_or(1.0f);
    moments_.clear();
  }
  if (!t && notingTick_ != tick) {
    const bool follows = notingTick_ && static_cast<std::uint16_t>(tick - *notingTick_) <= kLongestStep;
    previous_.swap(noting_);
    if (!follows) {
      previous_.clear();
    }
    noting_.clear();
    notingTick_ = tick;
  }
  const std::uint32_t scales = memory.mem_r32(node + kScales);
  Note now{.update = kind->update,
           .table = memory.mem_r32(node + kFrames),
           .records = records,
           .xScale = static_cast<std::int32_t>(scales & 0xFFFFu),
           .yScale = static_cast<std::int32_t>(scales >> 16),
           .shown = 1,
           .firstTick = tick};
  Flame flame{.node = node,
              .records = records,
              .earlier = std::nullopt,
              .weight = 1.0f,
              .xScale = now.xScale,
              .yScale = now.yScale,
              .hold = kind->hold,
              .shown = 1,
              .firstTick = std::nullopt,
              .baked = baked(memory, now.table, kind->hold, !t)};
  const Notes *notes = earlierNotes(tick);
  const auto found = notes != nullptr ? notes->find(node) : Notes::const_iterator{};
  if (notes != nullptr && found != notes->end() && found->second.update == now.update &&
      found->second.table == now.table) {
    const Note &earlier = found->second;
    flame.firstTick = earlier.firstTick;
    if (earlier.records != records) {
      flame.earlier = earlier.records;
      flame.weight = t ? std::clamp(*t - kPhaseLag, 0.0f, 1.0f) : 1.0f - kPhaseLag;
    } else {
      flame.shown = earlier.shown + 1u;
    }
    if (t) {
      const auto blend = [&t](std::int32_t from, std::int32_t to) {
        return static_cast<std::int32_t>(std::lround(static_cast<float>(from) + (static_cast<float>(to - from) * *t)));
      };
      flame.xScale = blend(earlier.xScale, now.xScale);
      flame.yScale = blend(earlier.yScale, now.yScale);
    }
  }
  if (!t) {
    now.shown = flame.shown;
    if (flame.firstTick) {
      now.firstTick = *flame.firstTick;
    }
    noting_[node] = now;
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
  if (flame.earlier && !flame.baked) {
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
  if (flame.baked) {
    nameMoment(flame, packet);
    sway(memory, flame, root, packet, static_cast<float>(scaleX) / 65536.0f);
  }
}

void BetterFire::nameMoment(const Flame &flame, std::uint32_t packet) {
  if (flame.hold <= 1u) {
    return;
  }
  const float moment =
      std::min((static_cast<float>(flame.shown - 1u) + runMoment_) / static_cast<float>(flame.hold), 1.0f);
  const auto at = std::ranges::lower_bound(moments_, packet, {}, &psx::present::ArtMoment::packet);
  if (at != moments_.end() && at->packet == packet) {
    at->moment = moment;
  } else {
    moments_.insert(at, {.packet = packet, .moment = moment});
  }
}

void BetterFire::sway(const psx::present::EmitMemory &memory,
                      const Flame &flame,
                      std::uint32_t root,
                      std::uint32_t packet,
                      float unitPixels) {
  Core &core = memory.core();
  // GT4 corners: 0 and 1 the top edge, 2 and 3 the bottom.
  std::array<GtePlace, 4> corners{};
  std::array<std::uint32_t, 4> uvs{};
  std::array<std::uint32_t, 4> colours{};
  for (std::uint32_t corner = 0; corner < 4u; ++corner) {
    corners.at(corner) = memory.loadVertex(packet + PackedRecord::kPacketScreen[corner]).place();
    uvs.at(corner) = memory.mem_r32(packet + PackedRecord::kPacketUv[corner]);
    colours.at(corner) = memory.mem_r32(packet + PackedRecord::kPacketColour[corner]);
  }
  const int top = static_cast<int>((uvs[0] >> 8) & 0xFFu);
  const int span = static_cast<int>((uvs[2] >> 8) & 0xFFu) - top;
  const float height = std::max(corners[2].y, corners[3].y) - std::min(corners[0].y, corners[1].y);
  int rows = kMostSwayRows;
  while (rows > 1 && height / static_cast<float>(rows) < kSwayRowPixels) {
    rows /= 2;
  }
  if (rows == 1 || span <= 0) {
    return;
  }
  const double ticks = clock_.ticks(core);
  const float phase = unit(mix(flame.node, 7u));
  // The shift at a share `f` down the flame: none at its base, the most at its tip.
  const auto shift = [&](float f) {
    const double turn = (ticks * kSwaySpeed) + (static_cast<double>(f) * kSwayWaves) + phase;
    return kSwayReach * unitPixels * (1.0f - f) * static_cast<float>(std::sin(2.0 * std::numbers::pi * turn));
  };
  const auto at = [&](std::uint32_t upper, std::uint32_t lower, float f) {
    const GtePlace &a = corners.at(upper);
    const GtePlace &b = corners.at(lower);
    GtePlace place = a;
    place.x = a.x + ((b.x - a.x) * f) + shift(f);
    place.y = a.y + ((b.y - a.y) * f);
    place.z = a.z + ((b.z - a.z) * f);
    return psx::gte::ProjectedVertex::nearest(place);
  };
  const auto withV = [&uvs](std::uint32_t corner, int v) {
    return (uvs.at(corner) & ~0xFF00u) | (static_cast<std::uint32_t>(v) << 8);
  };
  // Row edges on whole texel rows, so each row's texture runs exactly as the whole quad's does.
  for (int row = rows - 1; row >= 0; --row) {
    const int upperV = top + ((span * row) / rows);
    const int lowerV = top + ((span * (row + 1)) / rows);
    const float upper = static_cast<float>(upperV - top) / static_cast<float>(span);
    const float lower = static_cast<float>(lowerV - top) / static_cast<float>(span);
    const std::array<psx::gte::ProjectedVertex, 4> placed{
        at(0, 2, upper), at(1, 3, upper), at(0, 2, lower), at(1, 3, lower)};
    const std::array<int, 4> vs{upperV, upperV, lowerV, lowerV};
    if (row == 0) {
      for (std::uint32_t corner = 0; corner < 4u; ++corner) {
        memory.storeVertex(packet + PackedRecord::kPacketScreen[corner], placed.at(corner));
        memory.mem_w32(packet + PackedRecord::kPacketUv[corner], withV(corner, vs.at(corner)));
      }
      continue;
    }
    psx::gpu::PacketBuffer<kGt4Words> part;
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      part.store(wordOf(PackedRecord::kPacketColour[corner]), colours.at(corner));
      part.storeVertex(wordOf(PackedRecord::kPacketScreen[corner]), placed.at(corner));
      part.store(wordOf(PackedRecord::kPacketUv[corner]), withV(corner, vs.at(corner)));
    }
    core.hostPackets.insertAfter(core, root, packet, part.view(), kFlameDraw);
  }
}

void BetterFire::embers(const psx::present::EmitMemory &memory, const Flame &flame, const Embers &embers) {
  const auto [root, packet, shade, scaleX] = embers;
  Core &core = memory.core();
  const double ticks = clock_.ticks(core);
  if (!flame.firstTick || memory.mem_r8(flame.node + kState) != kBurning) {
    return;
  }
  // The frame's width in its own units (the record's corner bytes at +0x1C/+0x1D), and pixels per unit, as the
  // guest's (offset * scale) >> 16 places a corner.
  const float left = static_cast<float>(memory.mem_r8s(flame.records + 0x1Cu));
  const float right = static_cast<float>(memory.mem_r8s(flame.records + 0x1Du));
  const float unitPixels = static_cast<float>(scaleX) / 65536.0f;
  const int lanes = std::min(static_cast<int>((right - left) / kEmberLane),
                             static_cast<int>((right - left) * unitPixels / kPixelsPerLane));
  if (lanes <= 0) {
    return;
  }
  const psx::gte::ProjectedVertex anchor = memory.loadVertex(fxpublish::kScreenXY);
  // The quad's top edge as the guest placed it, in frame units above the anchor; embers start clear of it.
  float quadTop = 0.0f;
  for (std::uint32_t corner = 0; corner < 4u; ++corner) {
    quadTop = std::min(quadTop,
                       static_cast<float>(memory.loadVertex(packet + PackedRecord::kPacketScreen[corner]).place().y -
                                          anchor.place().y) /
                           unitPixels);
  }
  const float base = quadTop - kEmberHalfHeight;
  const float rise = -quadTop * kEmberRise;
  // Embers in one lane share its life and keep at least their height apart.
  const int perLane = std::clamp(static_cast<int>(rise / (2.0f * kEmberHalfHeight)), 1, kMostEmbers / lanes);
  // The frame's UV words, CLUT and page with them, and the colour the flame is shaded with.
  std::array<std::uint32_t, 4> texels{};
  for (std::uint32_t corner = 0; corner < 4u; ++corner) {
    texels[corner] =
        PackedRecord::uvWord(memory, {.record = flame.records, .packet = 0, .corner = corner, .clutRows = 0});
  }
  const std::uint32_t code = memory.mem_r32(packet + PackedRecord::kPacketColour[0]) & 0xFF000000u;
  const std::uint32_t seed = mix(flame.node, memory.mem_r32(flame.node + kFrames));
  const float laneWidth = (right - left) / static_cast<float>(lanes);
  for (int lane = 0; lane < lanes; ++lane) {
    const std::uint32_t laneHash = mix(seed, static_cast<std::uint32_t>(lane));
    const float life = kShortestLife + (kLifeSpread * unit(mix(laneHash, 1u)));
    const float centre = left + (laneWidth * (static_cast<float>(lane) + 0.5f));
    for (int index = 0; index < perLane; ++index) {
      const double shifted =
          ticks + (static_cast<double>(unit(laneHash) + (static_cast<float>(index) / static_cast<float>(perLane))) *
                   static_cast<double>(life));
      const double cycle = std::floor(shifted / life);
      const auto age = static_cast<float>(shifted - (cycle * life));
      // Born after the flame was first drawn, so none appears mid-flight when it lights.
      const auto born = static_cast<std::uint16_t>(static_cast<std::int64_t>(std::floor(ticks - age)));
      if (static_cast<std::int16_t>(born - *flame.firstTick) < 0) {
        continue;
      }
      const float u = age / life;
      // Each cycle of an ember sways its own way.
      const std::uint32_t path = mix(mix(laneHash, static_cast<std::uint32_t>(index)),
                                     static_cast<std::uint32_t>(static_cast<std::int64_t>(cycle)));
      const float turn = 2.0f * std::numbers::pi_v<float> * (u * (0.8f + unit(mix(path, 4u))) + unit(mix(path, 5u)));
      const float x = centre + (kEmberSway * unit(mix(path, 3u)) * std::sin(turn));
      const float y = base - (rise * u);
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
}

void BetterFire::sync(Core &core) {
  if (!ModSettings::betterFire()) {
    dropArt(core);
  }
}

void BetterFire::dropArt(Core &core) {
  if (sheet_) {
    core.game->textureReplacements.remove(sheet_->key);
    sheet_.reset();
  }
}

bool BetterFire::baked(const psx::present::EmitMemory &memory, std::uint32_t table, std::uint32_t hold, bool make) {
  using psx::present::TextureReplacements;
  Core &core = memory.core();
  TextureReplacements &replacements = core.game->textureReplacements;
  // The frames' cells: one page and CLUT, one size, their bounds.
  std::array<std::uint32_t, kSheetFrames> cells{};
  std::uint32_t page = 0;
  std::uint32_t clut = 0;
  int cellWidth = 0;
  int cellHeight = 0;
  int u0 = 256;
  int v0 = 256;
  int u1 = 0;
  int v1 = 0;
  for (std::uint32_t frame = 0; frame < kSheetFrames; ++frame) {
    const std::uint32_t record = memory.mem_r32(table + (frame * 4u));
    if (PackedRecord::count(memory, record) != 1u) {
      return false;
    }
    std::array<std::uint32_t, 3> words{};
    for (std::uint32_t corner = 0; corner < 3u; ++corner) {
      words.at(corner) = PackedRecord::uvWord(memory, {.record = record, .packet = 0, .corner = corner, .clutRows = 0});
    }
    const std::array<std::uint32_t, 4> uvs{words[0] & 0xFFFFu, words[1] & 0xFFFFu, words[2] & 0xFFFFu, words[2] >> 16};
    int low = 255;
    int high = 0;
    int top = 255;
    int bottom = 0;
    for (const std::uint32_t uv : uvs) {
      low = std::min(low, static_cast<int>(uv & 0xFFu));
      high = std::max(high, static_cast<int>(uv & 0xFFu));
      top = std::min(top, static_cast<int>(uv >> 8));
      bottom = std::max(bottom, static_cast<int>(uv >> 8));
    }
    if (frame == 0u) {
      page = (words[1] >> 16) & 0xFFFFu;
      clut = words[0] >> 16;
      cellWidth = high + 1 - low;
      cellHeight = bottom + 1 - top;
    } else if (((words[1] >> 16) & 0xFFFFu) != page || words[0] >> 16 != clut || high + 1 - low != cellWidth ||
               bottom + 1 - top != cellHeight) {
      return false;
    }
    cells.at(frame) = static_cast<std::uint32_t>(low) | (static_cast<std::uint32_t>(top) << 8);
    u0 = std::min(u0, low);
    v0 = std::min(v0, top);
    u1 = std::max(u1, high + 1);
    v1 = std::max(v1, bottom + 1);
  }
  const psx::gpu::TexPage texPage = psx::gpu::decodeTexPage(static_cast<std::uint16_t>(page));
  if (texPage.depth != psx::gpu::TexDepth::Indexed4) {
    return false;
  }
  constexpr int kPer = 4; // texels a halfword at 4 bits
  const psx::gpu::RecordRect halfwords{
      texPage.x + (u0 / kPer), texPage.y + v0, texPage.x + ((u1 + kPer - 1) / kPer), texPage.y + v1};
  const std::span<const TextureReplacements::Upload> uploads = replacements.uploads();
  const auto upload = std::ranges::find_if(uploads, [&halfwords](const TextureReplacements::Upload &live) {
    return live.rect.x0 <= halfwords.x0 && live.rect.y0 <= halfwords.y0 && live.rect.x1 >= halfwords.x1 &&
           live.rect.y1 >= halfwords.y1 && std::ranges::none_of(live.written.rects(), [&](const auto &part) {
             return psx::gpu::rectsOverlap(part, halfwords);
           });
  });
  if (upload == uploads.end()) {
    return false;
  }
  const psx::gpu::DeviceVram vram = core.gpuDevice().vram();
  const psx::gpu::VramPoint clutAt = psx::gpu::decodeClut(static_cast<std::uint16_t>(clut));
  std::array<std::uint16_t, 16> palette{};
  vram.read({clutAt.x, clutAt.y, 16, 1}, palette);
  const std::uint64_t clutHash = TextureReplacements::clutHash(palette);
  if (sheet_ && sheet_->key.upload == upload->hash && sheet_->key.clut == clutHash && sheet_->cells == cells &&
      sheet_->hold == hold) {
    return true;
  }
  if (!make || refused_ == upload->hash) {
    return false;
  }
  // The cells' texels through the CLUT: an empty entry adds nothing, and every other must be semi-transparent, or the
  // art (all semi-transparent) would blend what the guest draws opaque.
  const int across = halfwords.x1 - halfwords.x0;
  std::vector<std::uint16_t> region(static_cast<std::size_t>(across * (v1 - v0)));
  vram.read({halfwords.x0, halfwords.y0, across, v1 - v0}, region);
  const auto texel = [&](int u, int v) -> std::optional<Rgb> {
    const int column = u - (halfwords.x0 - texPage.x) * kPer;
    const std::uint16_t word = region[static_cast<std::size_t>(((v - v0) * across) + (column / kPer))];
    const std::uint16_t entry = palette.at(static_cast<std::size_t>((word >> ((column % kPer) * 4)) & 0xFu));
    if (entry == 0u) {
      return Rgb{};
    }
    if ((entry & 0x8000u) == 0u) {
      return std::nullopt;
    }
    const psx::gpu::VramPixel pixel = psx::gpu::decodeVramPixel(entry);
    return Rgb{static_cast<float>(pixel.red) / 31.0f,
               static_cast<float>(pixel.green) / 31.0f,
               static_cast<float>(pixel.blue) / 31.0f};
  };
  std::array<std::vector<Rgb>, kSheetFrames> smoothed;
  for (std::size_t frame = 0; frame < kSheetFrames; ++frame) {
    const int cellU = static_cast<int>(cells.at(frame) & 0xFFu);
    const int cellV = static_cast<int>(cells.at(frame) >> 8);
    std::vector<Rgb> texels(static_cast<std::size_t>(cellWidth * cellHeight));
    for (int v = 0; v < cellHeight; ++v) {
      for (int u = 0; u < cellWidth; ++u) {
        const std::optional<Rgb> value = texel(cellU + u, cellV + v);
        if (!value) {
          lucent::warn("fire", "the flame sheet's CLUT {:04X} draws texels opaque; no art", clut);
          refused_ = upload->hash;
          return false;
        }
        texels[static_cast<std::size_t>((v * cellWidth) + u)] = *value;
      }
    }
    smoothed.at(frame) = smooth(texels, cellWidth, cellHeight, kArtScale);
  }
  TextureReplacements::Art art{.upload = upload->hash,
                               .texMode = 0,
                               .clut = clutHash,
                               .indexed = false,
                               .scale = kArtScale,
                               .x = (texPage.x * kPer) + u0 - (upload->rect.x0 * kPer),
                               .y = texPage.y + v0 - upload->rect.y0,
                               .width = (u1 - u0) * kArtScale,
                               .height = (v1 - v0) * kArtScale,
                               .phases = kArtPhases,
                               .semiTransparent = true,
                               .rgba = {}};
  art.rgba.assign(static_cast<std::size_t>(art.width * art.height * kArtPhases) * 4u, 0);
  const int cellPixels = cellWidth * kArtScale;
  for (int phase = 0; phase < kArtPhases; ++phase) {
    // Phase i is drawn at moments up to (i + 1) / phases of the frame's hold: this frame's share there, a quarter tick
    // behind, so each present of the hold moves the fade on by the same step.
    const float share = std::clamp((static_cast<float>(phase + 1) / static_cast<float>(kArtPhases)) -
                                       (kPhaseLag / static_cast<float>(hold)),
                                   0.0f,
                                   1.0f);
    std::uint8_t *image = art.rgba.data() + (static_cast<std::size_t>(phase * art.width * art.height) * 4u);
    for (std::size_t frame = 0; frame < kSheetFrames; ++frame) {
      const std::vector<Rgb> &now = smoothed.at(frame);
      const std::vector<Rgb> &before = smoothed.at((frame + kSheetFrames - 1u) % kSheetFrames);
      const int left = (static_cast<int>(cells.at(frame) & 0xFFu) - u0) * kArtScale;
      const int top = (static_cast<int>(cells.at(frame) >> 8) - v0) * kArtScale;
      for (int y = 0; y < cellHeight * kArtScale; ++y) {
        for (int x = 0; x < cellPixels; ++x) {
          const auto at = static_cast<std::size_t>((y * cellPixels) + x);
          std::uint8_t *out = image + (static_cast<std::size_t>(((top + y) * art.width) + left + x) * 4u);
          float brightest = 0.0f;
          for (std::size_t c = 0; c < 3u; ++c) {
            const float value = std::clamp((share * now[at][c]) + ((1.0f - share) * before[at][c]), 0.0f, 1.0f);
            brightest = std::max(brightest, value);
            out[c] = static_cast<std::uint8_t>((value * 255.0f) + 0.5f);
          }
          // What rounds to black at 5 bits adds nothing: left out.
          out[3] = brightest * 31.0f >= 0.5f ? 0xFFu : 0u;
        }
      }
    }
  }
  dropArt(core);
  sheet_ = Sheet{.key = {.upload = art.upload, .texMode = art.texMode, .clut = art.clut, .indexed = art.indexed},
                 .cells = cells,
                 .hold = hold};
  replacements.add(std::move(art));
  return true;
}

} // namespace tomba::render
