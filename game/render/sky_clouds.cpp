// game/render/sky_clouds.cpp — SkyClouds. See sky_clouds.h.
#include "sky_clouds.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace tomba::render {
namespace {

// The grid node's map width and height (u8), tile table (u32), scroll spans a turn across and down (u16).
constexpr std::uint32_t kWidth = 0x10u;
constexpr std::uint32_t kHeight = 0x11u;
constexpr std::uint32_t kTiles = 0x14u;
constexpr std::uint32_t kTurnAcross = 0x2Cu;
constexpr std::uint32_t kTurnDown = 0x2Eu;
constexpr int kTilePixels = 16;
// The scroll step's offset across: half a turn's pixels plus half the screen (TileGridLayer::scrollStep).
constexpr double kScreenWidth = 320.0;
constexpr double kAngleUnits = 4096.0;
// A00's palette cycle animates palettes 3-5, the sea (field-tile-grid.md); rows of lower palettes are sky.
constexpr std::uint16_t kFirstSeaPalette = 3;
// The ground map (g_GroundMap, a00-sea-and-water.md): s16 columns along world x, s16 rows along z, of these cells.
constexpr std::uint32_t kGroundMap = 0x800ECF78u;
constexpr double kGroundCell = 640.0;
// World units from the middle of the ground map to each puff: past the field, near enough to shift as the eye
// crosses it.
constexpr double kDistance = 60000.0;
constexpr double kTickWrap = 65536.0;

struct Run {
  int firstColumn; // where the run starts going right, wrapping round the map
  int columns;
  int highestRow;
  int lowestRow;
};

struct Sky {
  std::vector<Run> runs;
  int horizonRow = 0; // the first row with sea in it
};

// The map's sky rows (above the first with a sea palette) and in them each connected run of cloud cells: those
// that differ from their row's commonest tile, the row's plain sky.
Sky cloudRuns(const psx::present::EmitMemory &memory, std::uint32_t node) {
  const int width = memory.mem_r8(node + kWidth);
  const int height = memory.mem_r8(node + kHeight);
  // The whole map in one read: the words from the one holding its first tile through the one holding its last.
  const std::uint32_t tiles = memory.mem_r32(node + kTiles);
  const std::uint32_t first = tiles & ~3u;
  const std::uint32_t skip = (tiles - first) / 2u;
  std::vector<std::uint32_t> words((skip + static_cast<std::uint32_t>(width * height) + 1u) / 2u);
  memory.readWords(first, words);
  const auto tileAt = [&](int row, int column) {
    const std::uint32_t half = skip + static_cast<std::uint32_t>(row * width + column);
    return static_cast<std::uint16_t>(words[half / 2u] >> (16u * (half % 2u)));
  };
  Sky sky{.horizonRow = height};
  std::vector<bool> cloud(static_cast<std::size_t>(width * height));
  for (int row = 0; row < height && sky.horizonRow == height; ++row) {
    std::vector<std::uint16_t> sorted;
    for (int column = 0; column < width; ++column) {
      const std::uint16_t tile = tileAt(row, column);
      if (((tile >> 8u) & 0xFu) >= kFirstSeaPalette) {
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
    for (int column = 0; column < width; ++column) {
      cloud[static_cast<std::size_t>(row * width + column)] = tileAt(row, column) != plain;
    }
  }
  std::vector<int> label(cloud.size(), -1);
  for (std::size_t start = 0; start < cloud.size(); ++start) {
    if (!cloud[start] || label[start] >= 0) {
      continue;
    }
    const int id = static_cast<int>(sky.runs.size());
    std::vector<bool> columns(static_cast<std::size_t>(width));
    Run run{.firstColumn = 0, .columns = 0, .highestRow = height, .lowestRow = 0};
    std::vector<std::size_t> open{start};
    label[start] = id;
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
        if (cloud[next] && label[next] < 0) {
          label[next] = id;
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

psx::present::SkyScene SkyClouds::scene(const psx::present::EmitMemory &memory, std::uint32_t node, double ticks) {
  psx::present::SkyScene scene;
  const int width = memory.mem_r8(node + kWidth);
  const int height = memory.mem_r8(node + kHeight);
  const double across = memory.mem_r16(node + kTurnAcross);
  const double down = memory.mem_r16(node + kTurnDown);
  if (width == 0 || height == 0 || across == 0.0 || down == 0.0) {
    return scene;
  }
  const std::uint32_t ground = memory.mem_r32(kGroundMap);
  const double middleX = memory.mem_r16s(ground) * kGroundCell / 2.0;
  const double middleZ = memory.mem_r16s(ground + 2u) * kGroundCell / 2.0;
  const double radiansAcross = 2.0 * std::numbers::pi / across;
  const double radiansDown = 2.0 * std::numbers::pi / down;
  // The yaw (angle units) whose screen centre shows panorama column x, and the panorama's repeat.
  const auto yawOf = [&](double x) {
    return ((across + kScreenWidth) / 2.0 - x) * kAngleUnits / across;
  };
  const double mapPixels = static_cast<double>(width * kTilePixels);
  const auto repeats = static_cast<int>(std::lround(across / mapPixels));
  const double repeatUnits = mapPixels * kAngleUnits / across;
  const double drift = repeatUnits * ticks / kTickWrap;
  const Sky sky = cloudRuns(memory, node);
  // The painted horizon: the middle of the first sea row, a tile's centre being its column and row times 16.
  const double horizon = kTilePixels * sky.horizonRow;
  std::size_t slot = 0;
  for (const Run &run : sky.runs) {
    const double centre = kTilePixels * (run.firstColumn + (run.columns - 1) / 2.0);
    const double bottom = kTilePixels * run.lowestRow + kTilePixels / 2.0;
    const double elevation = (horizon - bottom) * radiansDown;
    const double halfWidth = kDistance * std::tan(run.columns * kTilePixels * radiansAcross / 2.0);
    const double rows = run.lowestRow - run.highestRow + 1;
    const double tall = 2.0 * rows / run.columns;
    for (int k = 0; k < repeats && slot < psx::present::SkyScene::kPuffs; ++k, ++slot) {
      const double yaw = (yawOf(centre) + k * repeatUnits + drift) * 2.0 * std::numbers::pi / kAngleUnits;
      const double level = kDistance * std::cos(elevation);
      scene.puffs.at(slot) = {static_cast<float>(middleX - std::sin(yaw) * level),
                              static_cast<float>(kDistance * std::sin(elevation)),
                              static_cast<float>(middleZ + std::cos(yaw) * level),
                              static_cast<float>(halfWidth)};
      scene.shapes.at(slot) = {static_cast<float>(std::cos(yaw)),
                               static_cast<float>(std::sin(yaw)),
                               static_cast<float>(run.highestRow * width + run.firstColumn + 1),
                               static_cast<float>(tall)};
    }
  }
  return scene;
}

} // namespace tomba::render
