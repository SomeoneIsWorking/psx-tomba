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
// Palette 0's clouds are the high band (field-tile-grid.md): thin wisps, where the low cumulus is dense. Optical depth
// across a lobe's diameter, and the smallest lobe (texels) each fills its silhouette with.
constexpr std::uint16_t kHighPalette = 0;
constexpr float kThinDensity = 0.8F;
constexpr float kDenseDensity = 9.0F;
constexpr double kThinLobe = 1.0;
constexpr double kDenseLobe = 1.5;
// The largest lobe (texels): the high band's wisps are streaks, and a cumulus crown is many bumps, not one dome.
constexpr double kThinLobeLargest = 4.0;
constexpr double kDenseLobeLargest = 6.0;
// A texel is the cloud's where a channel differs from the plain sky's by this many 5-bit levels; less is the sprite's
// fringe blending into the sky. The high band keeps only its streaks' cores: texels at least this opaque, their
// difference from the plain sky over white's.
constexpr int kSilhouetteStep = 3;
constexpr double kThinCore = 0.45;
// A lobe is skipped whose centre lies within this share of a larger one's room (its distance inside the silhouette),
// so each bulge of the silhouette takes its own.
constexpr double kLobeSpacing = 0.55;
// The lobes a form takes before the scene's are shared out between the forms.
constexpr std::size_t kFormLobes = 80;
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

// A sprite's silhouette: which texels of its box are cloud.
struct Silhouette {
  int width = 0;
  int height = 0;
  std::vector<bool> cloud;
  [[nodiscard]] bool at(int x, int y) const {
    return x >= 0 && y >= 0 && x < width && y < height && cloud[static_cast<std::size_t>(y * width + x)];
  }
};

// Each texel's distance (texels) to the nearest one outside the silhouette: a two-pass 3-4 chamfer.
std::vector<double> insideDistance(const Silhouette &shape) {
  constexpr int kFar = 1 << 20;
  std::vector<int> d(shape.cloud.size());
  const auto cell = [&](int x, int y) -> int & {
    return d[static_cast<std::size_t>(y * shape.width + x)];
  };
  const auto get = [&](int x, int y) {
    return (x < 0 || y < 0 || x >= shape.width || y >= shape.height) ? 0 : cell(x, y);
  };
  for (int y = 0; y < shape.height; ++y) {
    for (int x = 0; x < shape.width; ++x) {
      cell(x, y) =
          shape.at(x, y)
              ? std::min({kFar, get(x - 1, y) + 3, get(x, y - 1) + 3, get(x - 1, y - 1) + 4, get(x + 1, y - 1) + 4})
              : 0;
    }
  }
  for (int y = shape.height - 1; y >= 0; --y) {
    for (int x = shape.width - 1; x >= 0; --x) {
      if (cell(x, y) > 0) {
        cell(x, y) =
            std::min({cell(x, y), get(x + 1, y) + 3, get(x, y + 1) + 3, get(x + 1, y + 1) + 4, get(x - 1, y + 1) + 4});
      }
    }
  }
  std::vector<double> out(d.size());
  std::ranges::transform(d, out.begin(), [](int v) {
    return v / 3.0;
  });
  return out;
}

} // namespace

void SkyClouds::build(const psx::present::EmitMemory &memory, std::uint32_t node) {
  forms_.clear();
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
  const auto isCloud = [](const psx::gpu::VramPixel &a, const psx::gpu::VramPixel &plain, bool thin) {
    const int step =
        std::max({std::abs(a.red - plain.red), std::abs(a.green - plain.green), std::abs(a.blue - plain.blue)});
    constexpr int kWhite = 31;
    const int toWhite = std::max({kWhite - plain.red, kWhite - plain.green, kWhite - plain.blue, 1});
    return step >= kSilhouetteStep && (!thin || step >= kThinCore * toWhite);
  };
  // One form a sprite: runs of the same rows and tiles are its copies on the panorama.
  std::vector<std::vector<std::uint16_t>> sprites;
  for (std::size_t id = 0; id < sky.runs.size(); ++id) {
    const Run &run = sky.runs[id];
    std::vector<std::uint16_t> sprite{static_cast<std::uint16_t>(run.highestRow),
                                      static_cast<std::uint16_t>(run.lowestRow),
                                      static_cast<std::uint16_t>(run.columns)};
    for (int row = run.highestRow; row <= run.lowestRow; ++row) {
      for (int c = 0; c < run.columns; ++c) {
        const auto at = static_cast<std::size_t>(row * width + (run.firstColumn + c) % width);
        sprite.push_back(sky.label[at] == static_cast<int>(id) ? sky.tile[at] : 0xFFFFu);
      }
    }
    const double centre = kTilePixels * (run.firstColumn + (run.columns - 1) / 2.0);
    const auto known = std::ranges::find(sprites, sprite);
    if (known != sprites.end()) {
      forms_[static_cast<std::size_t>(known - sprites.begin())].centres.push_back(centre);
      continue;
    }
    if (forms_.size() == psx::present::SkyScene::kForms) {
      continue;
    }
    const bool thin = run.palette == kHighPalette;
    // The run's box, cloud where its own cells' texels differ from the row's plain sky's.
    Silhouette shape{.width = run.columns * kTilePixels, .height = (run.lowestRow - run.highestRow + 1) * kTilePixels};
    shape.cloud.resize(static_cast<std::size_t>(shape.width * shape.height));
    for (int r = 0; r < run.lowestRow - run.highestRow + 1; ++r) {
      const int row = run.highestRow + r;
      for (int c = 0; c < run.columns; ++c) {
        const auto at = static_cast<std::size_t>(row * width + (run.firstColumn + c) % width);
        if (sky.label[at] != static_cast<int>(id)) {
          continue;
        }
        const std::uint16_t plain = sky.plain[static_cast<std::size_t>(row)];
        for (int v = 0; v < kTilePixels; ++v) {
          for (int u = 0; u < kTilePixels; ++u) {
            shape.cloud[static_cast<std::size_t>((r * kTilePixels + v) * shape.width + c * kTilePixels + u)] =
                isCloud(texel(sky.tile[at], u, v), texel(plain, u, v), thin);
          }
        }
      }
    }
    // A cumulus is solid from its crown to its base: its paler middle, near the sky's colour, is still the cloud.
    for (int x = 0; x < shape.width && !thin; ++x) {
      int top = shape.height;
      int bottom = -1;
      for (int y = 0; y < shape.height; ++y) {
        top = shape.at(x, y) ? std::min(top, y) : top;
        bottom = shape.at(x, y) ? y : bottom;
      }
      for (int y = top; y < bottom; ++y) {
        shape.cloud[static_cast<std::size_t>(y * shape.width + x)] = true;
      }
    }
    int lowest = -1;
    for (int y = 0; y < shape.height; ++y) {
      for (int x = 0; x < shape.width; ++x) {
        lowest = shape.at(x, y) ? y : lowest;
      }
    }
    if (lowest < 0) {
      continue;
    }
    // Lobes largest first, one wherever the silhouette is not already near a larger one's middle.
    const double smallest = thin ? kThinLobe : kDenseLobe;
    const std::vector<double> inside = insideDistance(shape);
    std::vector<int> order;
    for (int at = 0; at < static_cast<int>(inside.size()); ++at) {
      if (inside[static_cast<std::size_t>(at)] >= smallest) {
        order.push_back(at);
      }
    }
    std::ranges::stable_sort(order, [&](int a, int b) {
      return inside[static_cast<std::size_t>(a)] > inside[static_cast<std::size_t>(b)];
    });
    Form form{.centres = {centre},
              .baseY = kTilePixels * run.highestRow - kTilePixels / 2.0 + lowest + 1.0,
              .density = thin ? kThinDensity : kDenseDensity};
    std::vector<double> room;
    for (const int at : order) {
      if (form.lobes.size() == kFormLobes) {
        break;
      }
      const double x = (at % shape.width) + 0.5 - shape.width / 2.0;
      const double y = (lowest + 1.0) - ((at / shape.width) + 0.5);
      const double inner = inside[static_cast<std::size_t>(at)];
      bool near = false;
      for (std::size_t j = 0; j < form.lobes.size() && !near; ++j) {
        near = std::hypot(x - form.lobes[j][0], y - form.lobes[j][1]) < kLobeSpacing * room[j];
      }
      if (!near) {
        const double radius = std::min(inner, thin ? kThinLobeLargest : kDenseLobeLargest);
        form.lobes.push_back({static_cast<float>(x), static_cast<float>(y), 0.0F, static_cast<float>(radius)});
        room.push_back(inner);
      }
    }
    lucent::debug("sky",
                  "cloud form {}: rows {}-{}, {}x{} texels, {} cloud texels, {} lobes, largest {:.1f}",
                  forms_.size(),
                  run.highestRow,
                  run.lowestRow,
                  shape.width,
                  shape.height,
                  std::ranges::count(shape.cloud, true),
                  form.lobes.size(),
                  form.lobes.empty() ? 0.0F : form.lobes.front()[3]);
    sprites.push_back(std::move(sprite));
    forms_.push_back(std::move(form));
  }
  // The scene's lobes shared out by each form's count; a form keeps its largest.
  std::size_t total = 0;
  for (const Form &form : forms_) {
    total += form.lobes.size();
  }
  for (Form &form : forms_) {
    if (total > psx::present::SkyScene::kLobes) {
      form.lobes.resize(form.lobes.size() * psx::present::SkyScene::kLobes / total);
    }
    // The bounding sphere about the middle of its height, with room for the seed's nudges.
    float top = 0.0F;
    for (const auto &lobe : form.lobes) {
      top = std::max(top, lobe[1] + lobe[3]);
    }
    form.boundHeight = top / 2.0F;
    for (const auto &lobe : form.lobes) {
      form.boundRadius =
          std::max(form.boundRadius, std::hypot(lobe[0], lobe[1] - form.boundHeight, lobe[3] * 0.5F) + lobe[3] * 1.2F);
    }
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
  if (key != key_ || forms_.empty()) {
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
  // A texel's span at the clouds' distance, the same across and up so no form is stretched.
  const double scale = kDistance * radiansAcross;
  std::size_t slot = 0;
  std::size_t lobe = 0;
  for (std::size_t f = 0; f < forms_.size(); ++f) {
    const Form &form = forms_[f];
    // The base's elevation from the eye: the painted one over the painted horizon, less the horizon's dip.
    const double elevation = (horizonY_ - form.baseY) * radiansDown - out.horizonDip;
    scene.forms.at(f) = {static_cast<float>(view.eyeHeight + kDistance * std::tan(elevation)),
                         static_cast<float>(lobe),
                         static_cast<float>(form.lobes.size()),
                         form.density};
    scene.bounds.at(f) = {static_cast<float>(scale), form.boundRadius, form.boundHeight, 0.0F};
    for (const auto &l : form.lobes) {
      scene.lobes.at(lobe++) = l;
    }
    for (const double centre : form.centres) {
      for (int k = 0; k < repeats && slot < psx::present::SkyScene::kPuffs; ++k, ++slot) {
        const double yaw = (yawOf(centre) + k * repeatUnits + drift) * 2.0 * std::numbers::pi / kAngleUnits;
        // The form's x runs across the line of sight, its sprite's left to right.
        scene.puffs.at(slot) = {static_cast<float>(view.eyeX - std::sin(yaw) * kDistance),
                                static_cast<float>(view.eyeZ + std::cos(yaw) * kDistance),
                                static_cast<float>(yaw),
                                static_cast<float>(f + 1)};
      }
    }
  }
  return out;
}

} // namespace tomba::render
