// game/render/better_lava.cpp — BetterLava. See better_lava.h.
#include "better_lava.h"

#include "clipped_water.h"
#include "core.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "gp0_primitive_decode.h"
#include "gpu_device.h"
#include "host_entry_words.h"
#include "lava_floor.h"
#include "replay_frame.h"
#include "view_clip.h"
#include "wide_window.h"

#include <cmath>
#include <numbers>
#include <span>

namespace tomba::render {
namespace {

using psx::present::LavaShade;

constexpr double kTurn = 4096.0; // angle units a turn (libgte)
// The sway about a vertex's home, world units (FUN_801311FC): across, and up at a quarter of the angle.
constexpr double kSwayAcross = 256.0;
constexpr double kSwayUp = 64.0;
// The CLUT entries of the pictures' darkest, middle and brightest texels: sixteen even steps of red.
constexpr std::array<std::size_t, 3> kRampEntries{0, 8, 15};
// The shade's triangle: GP0 20h, whose colour shows only where the shade cannot be drawn.
constexpr std::uint32_t kTriangle = 0x20000050u;
constexpr std::size_t kTriangleWords = 4;
// A cell's corners in pattern tiles from its first, and its halves.
constexpr std::array<std::array<int, 2>, 4> kCorner{{{0, 0}, {1, 0}, {0, 1}, {1, 1}}};
constexpr std::array<std::array<std::size_t, 3>, 2> kHalves{{{0, 1, 2}, {1, 3, 2}}};

struct Cell {
  std::array<std::uint8_t, 4> vertices;
  std::uint8_t lit; // bit 3 - n: corner n is lit
};
using Cells = std::array<Cell, LavaFloor::kCellCount>;

Cells readCells(const psx::present::EmitMemory &memory) {
  Cells cells{};
  for (std::uint32_t i = 0; i < cells.size(); ++i) {
    const std::uint32_t at = LavaFloor::kCells + (i * LavaFloor::kCellBytes);
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      cells.at(i).vertices.at(corner) = memory.mem_r8(at + corner);
    }
    cells.at(i).lit = memory.mem_r8(at + 4u);
  }
  return cells;
}

// Where each vertex stands on the floor's grid. Every guest cell shows its whole picture, so its neighbours meet it on
// the same corners: one pattern runs through them all.
std::array<std::array<int, 2>, BetterLava::kVertices> gridOf(const Cells &cells) {
  std::array<std::optional<std::array<int, 2>>, BetterLava::kVertices> at{};
  at.at(cells.front().vertices.front()) = {0, 0};
  for (bool grown = true; grown;) {
    grown = false;
    for (const Cell &cell : cells) {
      for (std::size_t known = 0; known < 4; ++known) {
        const std::optional<std::array<int, 2>> from = at.at(cell.vertices.at(known));
        if (!from) {
          continue;
        }
        for (std::size_t n = 0; n < 4; ++n) {
          std::optional<std::array<int, 2>> &to = at.at(cell.vertices.at(n));
          if (!to) {
            to = {(*from)[0] + kCorner.at(n)[0] - kCorner.at(known)[0],
                  (*from)[1] + kCorner.at(n)[1] - kCorner.at(known)[1]};
            grown = true;
          }
        }
        break;
      }
    }
  }
  std::array<std::array<int, 2>, BetterLava::kVertices> grid{};
  for (std::size_t i = 0; i < grid.size(); ++i) {
    grid.at(i) = at.at(i).value_or(std::array<int, 2>{});
  }
  return grid;
}

std::array<std::uint32_t, 3> rampOf(const psx::present::EmitMemory &memory) {
  std::array<std::uint16_t, 16> palette{};
  const psx::gpu::VramPoint at = psx::gpu::decodeClut(LavaFloor::kClutWord);
  memory.core().gpuDevice().vram().read({at.x, at.y, static_cast<int>(palette.size()), 1}, std::span(palette));
  std::array<std::uint32_t, 3> ramp{};
  for (std::size_t i = 0; i < ramp.size(); ++i) {
    const psx::gpu::VramPixel pixel = psx::gpu::decodeVramPixel(palette.at(kRampEntries.at(i)));
    ramp.at(i) = (static_cast<std::uint32_t>(pixel.red) << 3u) | (static_cast<std::uint32_t>(pixel.green) << 11u) |
                 (static_cast<std::uint32_t>(pixel.blue) << 19u);
  }
  return ramp;
}

} // namespace

BetterLava::Angles BetterLava::angles(const psx::present::EmitMemory &memory) {
  Angles angles{};
  for (std::uint32_t i = 0; i < angles.size(); ++i) {
    angles.at(i) = memory.mem_r16(LavaFloor::kAngles + (i * 2u));
  }
  return angles;
}

std::array<double, BetterLava::kVertices>
BetterLava::sway(const Angles &angles, const PlayClock::Moment &moment, bool replaying) {
  std::array<double, kVertices> now{};
  for (std::size_t i = 0; i < now.size(); ++i) {
    const int step = last_ ? static_cast<std::int16_t>(angles.at(i) - last_->at(i)) : 0;
    // Longer than a draw's: the level was entered anew.
    const bool entered = !last_ || std::abs(step) > LavaFloor::kLongestSwayStep;
    now.at(i) = entered ? static_cast<double>(static_cast<std::int16_t>(angles.at(i)))
                        : swayed_.at(i) + (moment.held ? 0.0 : static_cast<double>(moment.share) * step);
  }
  if (!replaying) {
    last_ = angles;
    swayed_ = now;
  }
  return now;
}

void BetterLava::draw(const psx::present::EmitMemory &memory,
                      const OrderingTable &table,
                      std::uint32_t packet,
                      const Angles &angles) {
  Core &core = memory.core();
  const PlayClock::Moment moment = clock_.now(core);
  const std::array<double, kVertices> swayed =
      sway(angles, moment, sessionOf(&core).drawReplay.frame().replaying().has_value());
  const Cells cells = readCells(memory);
  const std::array<std::array<int, 2>, kVertices> grid = gridOf(cells);

  std::array<ClipPoint, kVertices> points{};
  for (std::uint32_t i = 0; i < points.size(); ++i) {
    const double angle = swayed.at(i) * 2.0 * std::numbers::pi / kTurn;
    points.at(i) = {
        .x = static_cast<double>(memory.mem_r16s(LavaFloor::kHomes + (i * 4u))) + (std::cos(angle) * kSwayAcross),
        .y = static_cast<double>(LavaFloor::kFloorY) + (std::cos(angle / 4.0) * kSwayUp),
        .z = static_cast<double>(memory.mem_r16s(LavaFloor::kHomes + (i * 4u) + 2u)) + (std::sin(angle) * kSwayAcross),
        .u = static_cast<double>(grid.at(i)[0]),
        .v = static_cast<double>(grid.at(i)[1])};
  }
  const ViewClip::Projection projection = ViewClip::Projection::read(core.gte());
  ViewClip::placeExact(ViewClip::Pose::read(core.gte()), points);
  const psx::present::CullWindow window = wide_window::drawWindow(&core);
  const ViewClip::Columns columns{.left = static_cast<double>(window.left), .right = static_cast<double>(window.right)};

  const double whole = std::floor(moment.ticks);
  LavaShade shade{};
  shade.tick = static_cast<std::uint32_t>(static_cast<std::uint64_t>(whole));
  shade.share = static_cast<float>(moment.ticks - whole);
  shade.ramp = rampOf(memory);
  shade.strength = ModSettings::betterLavaStrength();

  for (const Cell &cell : cells) {
    for (const std::array<std::size_t, 3> &half : kHalves) {
      ClipPolygon triangle;
      for (const std::size_t corner : half) {
        ClipPoint point = points.at(cell.vertices.at(corner));
        point.r = (cell.lit & (8u >> corner)) != 0u ? 1.0 : 0.0;
        triangle.push(point);
      }
      const ClipPolygon part = ViewClip::visible(projection, triangle, columns, ViewClip::kHostNearest);
      for (std::size_t n = 1; n + 1 < part.size(); ++n) {
        const std::array<const ClipPoint *, 3> corners{&part[0], &part[n], &part[n + 1]};
        psx::gpu::PacketBuffer<kTriangleWords> words;
        words.store(0, kTriangle);
        for (std::size_t i = 0; i < corners.size(); ++i) {
          const ClipPoint &point = *corners.at(i);
          shade.corners.at(i) = {
              .x = static_cast<float>(point.u), .z = static_cast<float>(point.v), .light = static_cast<float>(point.r)};
          words.storeVertex(1u + i, ClippedWater::vertex(projection, point));
        }
        const auto entry = psx::gpu::HostEntryWords::lavaShade(shade);
        core.hostPackets.insertAfter(core, table.root(), packet, {entry, {}}, LavaFloor::kEntry);
        core.hostPackets.insertAfter(core, table.root(), packet, words.view(), LavaFloor::kEntry);
      }
    }
  }
}

} // namespace tomba::render
