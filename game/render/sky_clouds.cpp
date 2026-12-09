// game/render/sky_clouds.cpp — SkyClouds. See sky_clouds.h.
#include "sky_clouds.h"
#include "core.h"
#include "gpu_device.h"
#include "tile_grid_layer.h"
#include "vram_pixel.h"

#include <lucent/log.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <vector>

namespace tomba::render {
namespace {

// The grid node's texture page and base CLUT (u16), map width and height (u8), tile table (u32), scroll spans a turn
// across and down (u16).
constexpr std::uint32_t kTexPage = 0x04u;
constexpr std::uint32_t kClutBase = 0x06u;
constexpr std::uint32_t kWidth = 0x10u;
constexpr std::uint32_t kHeight = 0x11u;
constexpr std::uint32_t kTiles = 0x14u;
constexpr std::uint32_t kTurnAcross = 0x2Cu;
constexpr std::uint32_t kTurnDown = 0x2Eu;
constexpr int kTilePixels = 16;
constexpr double kAngleUnits = 4096.0;
// A00's palette cycle animates palettes 3-5, the sea (field-tile-grid.md); rows of lower palettes are sky.
constexpr std::uint16_t kFirstSeaPalette = 3;
// Palette 0's clouds are the high band (field-tile-grid.md), altocumulus; the rest cumulus.
constexpr std::uint16_t kHighPalette = 0;
// A texel is the cloud's where a channel differs from the plain sky's by this many 5-bit levels; less is the sprite's
// fringe blending into the sky.
constexpr int kSilhouetteStep = 3;
// A cumulus is at most this wide over its height; a wider slot is a bank of that many clouds side by side.
constexpr double kCumulusWidest = 2.5;
// Seeds stay small whole numbers, which the shader's hash takes exactly.
constexpr std::uint32_t kSeeds = 997u;
// World units from the eye to each cloud's base, past the horizon.
constexpr double kDistance = 60000.0;
constexpr double kTickWrap = 65536.0;

struct Run {
  int firstColumn; // where the run starts going right, wrapping round the map
  int columns;
  int highestRow;
  int lowestRow;
  std::uint16_t palette;
};

struct CloudMap {
  std::vector<Run> runs;
  std::vector<int> label;           // each cell's run, -1 for none
  std::vector<std::uint16_t> tile;  // each cell's tile
  std::vector<std::uint16_t> plain; // each sky row's plain tile
  int horizonRow = 0;               // the first row with sea in it
};

std::uint16_t paletteOf(std::uint16_t tile) {
  return static_cast<std::uint16_t>((tile >> 8u) & 0xFu);
}

// The map's sky rows (above the first with a sea palette) and in them each connected run of cloud cells: those
// that differ from their row's commonest tile, the row's plain sky.
CloudMap cloudRuns(const psx::present::EmitMemory &memory, std::uint32_t node) {
  const int width = memory.mem_r8(node + kWidth);
  const int height = memory.mem_r8(node + kHeight);
  // The whole map in one read: the words from the one holding its first tile through the one holding its last.
  const std::uint32_t tiles = memory.mem_r32(node + kTiles);
  const std::uint32_t first = tiles & ~3u;
  const std::uint32_t skip = (tiles - first) / 2u;
  std::vector<std::uint32_t> words((skip + static_cast<std::uint32_t>(width * height) + 1u) / 2u);
  memory.readWords(first, words);
  CloudMap sky{.label = std::vector<int>(static_cast<std::size_t>(width * height), -1),
               .tile = std::vector<std::uint16_t>(static_cast<std::size_t>(width * height)),
               .horizonRow = height};
  for (int at = 0; at < width * height; ++at) {
    const std::uint32_t half = skip + static_cast<std::uint32_t>(at);
    sky.tile[static_cast<std::size_t>(at)] = static_cast<std::uint16_t>(words[half / 2u] >> (16u * (half % 2u)));
  }
  const auto tileAt = [&](int row, int column) {
    return sky.tile[static_cast<std::size_t>(row * width + column)];
  };
  std::vector<bool> cloud(static_cast<std::size_t>(width * height));
  for (int row = 0; row < height && sky.horizonRow == height; ++row) {
    std::vector<std::uint16_t> sorted;
    for (int column = 0; column < width; ++column) {
      const std::uint16_t tile = tileAt(row, column);
      if (paletteOf(tile) >= kFirstSeaPalette) {
        sky.horizonRow = row;
        break;
      }
      sorted.push_back(tile);
    }
    if (sky.horizonRow != height) {
      break;
    }
    std::ranges::sort(sorted);
    std::uint16_t plain = sorted.front();
    std::ptrdiff_t most = 0;
    for (auto at = sorted.begin(); at != sorted.end();) {
      const auto next = std::ranges::upper_bound(at, sorted.end(), *at);
      if (next - at > most) {
        most = next - at;
        plain = *at;
      }
      at = next;
    }
    sky.plain.push_back(plain);
    for (int column = 0; column < width; ++column) {
      cloud[static_cast<std::size_t>(row * width + column)] = tileAt(row, column) != plain;
    }
  }
  for (std::size_t start = 0; start < cloud.size(); ++start) {
    if (!cloud[start] || sky.label[start] >= 0) {
      continue;
    }
    const int id = static_cast<int>(sky.runs.size());
    std::vector<bool> columns(static_cast<std::size_t>(width));
    Run run{
        .firstColumn = 0, .columns = 0, .highestRow = height, .lowestRow = 0, .palette = paletteOf(sky.tile[start])};
    std::vector<std::size_t> open{start};
    sky.label[start] = id;
    while (!open.empty()) {
      const std::size_t at = open.back();
      open.pop_back();
      const int row = static_cast<int>(at) / width;
      const int column = static_cast<int>(at) % width;
      columns[static_cast<std::size_t>(column)] = true;
      run.highestRow = std::min(run.highestRow, row);
      run.lowestRow = std::max(run.lowestRow, row);
      for (const auto [dr, dc] : {std::array{0, 1}, {0, -1}, {1, 0}, {-1, 0}}) {
        const int r = row + dr;
        if (r < 0 || r >= height) {
          continue;
        }
        const auto next = static_cast<std::size_t>(r * width + (column + dc + width) % width);
        if (cloud[next] && sky.label[next] < 0) {
          sky.label[next] = id;
          open.push_back(next);
        }
      }
    }
    run.columns = static_cast<int>(std::ranges::count(columns, true));
    for (int c = 0; c < width; ++c) {
      if (columns[static_cast<std::size_t>(c)] && !columns[static_cast<std::size_t>((c + width - 1) % width)]) {
        run.firstColumn = c;
        break;
      }
    }
    sky.runs.push_back(run);
  }
  return sky;
}

} // namespace

void SkyClouds::build(const psx::present::EmitMemory &memory, std::uint32_t node) {
  slots_.clear();
  const CloudMap sky = cloudRuns(memory, node);
  const int width = memory.mem_r8(node + kWidth);
  horizonY_ = kTilePixels * sky.horizonRow - kTilePixels / 2.0;
  const psx::gpu::TexPage page = psx::gpu::decodeTexPage(memory.mem_r16(node + kTexPage));
  if (page.depth != psx::gpu::TexDepth::Indexed4 && page.depth != psx::gpu::TexDepth::Indexed8) {
    return;
  }
  const std::uint16_t clutBase = memory.mem_r16(node + kClutBase);
  const std::span<const std::uint16_t> vram = memory.core().gpuDevice().vram().all();
  // A map cell's texel, through its own CLUT.
  const auto texel = [&](std::uint16_t tile, int u, int v) {
    const TileGridLayer::TileArt art = TileGridLayer::tileArt(tile, clutBase, TileGridLayer::kSeasideTileVBias);
    return psx::gpu::decodeVramPixel(
        psx::gpu::sampleTexel(vram, page, psx::gpu::decodeClut(art.clut), art.u + u, art.v + v));
  };
  const auto differs = [](const psx::gpu::VramPixel &a, const psx::gpu::VramPixel &b) {
    return std::max({std::abs(a.red - b.red), std::abs(a.green - b.green), std::abs(a.blue - b.blue)}) >=
           kSilhouetteStep;
  };
  for (std::size_t id = 0; id < sky.runs.size(); ++id) {
    const Run &run = sky.runs[id];
    // The box of the run's own texels that differ from the row's plain sky's, in panorama pixels from its first
    // cell's corner.
    int left = run.columns * kTilePixels;
    int right = -1;
    int top = (run.lowestRow - run.highestRow + 1) * kTilePixels;
    int bottom = -1;
    for (int row = run.highestRow; row <= run.lowestRow; ++row) {
      for (int c = 0; c < run.columns; ++c) {
        const auto at = static_cast<std::size_t>(row * width + (run.firstColumn + c) % width);
        if (sky.label[at] != static_cast<int>(id)) {
          continue;
        }
        const std::uint16_t plain = sky.plain[static_cast<std::size_t>(row)];
        for (int v = 0; v < kTilePixels; ++v) {
          for (int u = 0; u < kTilePixels; ++u) {
            if (differs(texel(sky.tile[at], u, v), texel(plain, u, v))) {
              const int x = c * kTilePixels + u;
              const int y = (row - run.highestRow) * kTilePixels + v;
              left = std::min(left, x);
              right = std::max(right, x);
              top = std::min(top, y);
              bottom = std::max(bottom, y);
            }
          }
        }
      }
    }
    if (right < left || bottom < top) {
      continue;
    }
    const double corner = kTilePixels * run.firstColumn - kTilePixels / 2.0;
    const double across = right - left + 1.0;
    const double tall = bottom - top + 1.0;
    const bool high = run.palette == kHighPalette;
    const int bank = high ? 1 : static_cast<int>(std::ceil(across / tall / kCumulusWidest));
    for (int part = 0; part < bank; ++part) {
      slots_.push_back({.centre = corner + left + (across * (part + 0.5) / bank),
                        .baseY = kTilePixels * run.highestRow - kTilePixels / 2.0 + bottom + 1.0,
                        .width = across / bank,
                        .height = tall,
                        .kind = high ? psx::present::SkyScene::kAltocumulus : psx::present::SkyScene::kCumulus,
                        .key = static_cast<std::uint32_t>(((run.highestRow * width + run.firstColumn) * 8) + part)});
    }
    lucent::debug("sky",
                  "cloud slots to {}: rows {}-{} from column {}, {}x{} texels",
                  slots_.size() - 1,
                  run.highestRow,
                  run.lowestRow,
                  run.firstColumn,
                  right - left + 1,
                  bottom - top + 1);
  }
}

SkyClouds::Sky
SkyClouds::read(const psx::present::EmitMemory &memory, std::uint32_t node, double ticks, const View &view) {
  Sky out;
  psx::present::SkyScene &scene = out.scene;
  const int width = memory.mem_r8(node + kWidth);
  const int height = memory.mem_r8(node + kHeight);
  const double across = memory.mem_r16(node + kTurnAcross);
  const double down = memory.mem_r16(node + kTurnDown);
  if (width == 0 || height == 0 || across == 0.0 || down == 0.0) {
    return out;
  }
  const Key key{.tiles = memory.mem_r32(node + kTiles),
                .texPage = memory.mem_r16(node + kTexPage),
                .clutBase = memory.mem_r16(node + kClutBase),
                .width = width,
                .height = height};
  if (key != key_ || slots_.empty()) {
    key_ = key;
    build(memory, node);
  }
  const double radiansAcross = 2.0 * std::numbers::pi / across;
  const double radiansDown = 2.0 * std::numbers::pi / down;
  // The yaw (angle units) whose screen centre shows panorama column x, and the panorama's repeat.
  const auto yawOf = [&](double x) {
    return ((across + 2.0 * TileGridLayer::kWalkCentreX) / 2.0 - x) * kAngleUnits / across;
  };
  const double mapPixels = static_cast<double>(width * kTilePixels);
  const auto repeats = static_cast<int>(std::lround(across / mapPixels));
  const double repeatUnits = mapPixels * kAngleUnits / across;
  const double drift = repeatUnits * ticks / kTickWrap;
  // With the camera level the painted horizon stands this far below the screen's centre.
  out.horizonDip = std::atan((TileGridLayer::levelScreenY(memory, node, horizonY_) - view.centreY) / view.focal);
  // A texel's span at the clouds' distance, the same across and up so no cloud is stretched.
  const double scale = kDistance * radiansAcross;
  std::size_t puff = 0;
  for (const Slot &slot : slots_) {
    // The base's elevation from the eye: the painted one over the painted horizon, less the horizon's dip.
    const double elevation = (horizonY_ - slot.baseY) * radiansDown - out.horizonDip;
    const double base = view.eyeHeight + kDistance * std::tan(elevation);
    for (int k = 0; k < repeats && puff < psx::present::SkyScene::kPuffs; ++k, ++puff) {
      const double yaw = (yawOf(slot.centre) + k * repeatUnits + drift) * 2.0 * std::numbers::pi / kAngleUnits;
      // Each copy round the turn its own cloud: the seed keyed to the slot's cell and repeat.
      const std::uint32_t seed = 1u + ((slot.key * 2654435761u) ^ (static_cast<std::uint32_t>(k) * 40503u)) % kSeeds;
      // The cloud's x runs across the line of sight.
      scene.puffs.at(puff) = {static_cast<float>(view.eyeX - std::sin(yaw) * kDistance),
                              static_cast<float>(view.eyeZ + std::cos(yaw) * kDistance),
                              static_cast<float>(yaw),
                              static_cast<float>(slot.kind)};
      scene.slots.at(puff) = {static_cast<float>(base),
                              static_cast<float>(slot.height * scale),
                              static_cast<float>(slot.width / slot.height),
                              static_cast<float>(seed)};
    }
  }
  return out;
}

} // namespace tomba::render
