#include "room_view.h"

#include "context.h"
#include "core.h"
#include "mesh_chunk.h"
#include "section_camera.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <lucent/log.h>
#include <optional>

namespace tomba1 {
namespace {

using psx::present::HorizontalMargins;
using psx::present::kUnboundedPicture;

// The camera matrix the room is drawn through: nine s16, then the translation; its H and the picture's centre.
constexpr std::uint32_t kViewCamera = 0x1F8000C0u;
constexpr std::uint32_t kViewTranslation = kViewCamera + 0x14u;
constexpr double kFocal = 544.0;
constexpr double kCentreY = 112.0;
constexpr double kNear = 100.0;
// The 4:3 picture's left column in the world.
constexpr std::uint32_t kCameraX = 0x1F800176u;

constexpr int kRows = MeshChunk::kGuestRows;
constexpr int kColumns = 240; // past any widening's reach on one side
constexpr int kFullRows = kRows * 9 / 10;
constexpr int kHeights = 6; // camera heights looked from, over the section's range
constexpr double kStep = 32.0;

struct Camera {
  std::array<double, 9> rotation{};
  std::array<double, 3> translation{};

  static Camera read(Core &core) {
    Camera camera;
    for (std::uint32_t n = 0; n < 9; ++n) {
      camera.rotation.at(n) = static_cast<std::int16_t>(core.mem_r16(kViewCamera + (n * 2u))) / 4096.0;
    }
    for (std::uint32_t n = 0; n < 3; ++n) {
      camera.translation.at(n) = static_cast<std::int32_t>(core.mem_r32(kViewTranslation + (n * 4u)));
    }
    return camera;
  }

  [[nodiscard]] std::array<double, 3> place(const ModelVertex &v) const {
    std::array<double, 3> out{};
    for (std::size_t r = 0; r < 3; ++r) {
      out.at(r) = (rotation.at(r * 3) * v.x) + (rotation.at((r * 3) + 1) * v.y) + (rotation.at((r * 3) + 2) * v.z) +
                  translation.at(r);
    }
    return out;
  }
};

// Whether the follow camera holds the view: its translation is the camera's place, not an event's or a turn's.
bool followed(Core &core) {
  const auto x = static_cast<std::int32_t>(core.mem_r32(kViewTranslation));
  return std::abs(x + static_cast<std::int16_t>(core.mem_r16(kCameraX)) + (MeshChunk::kGuestWidth / 2)) <= 2;
}

// How far the camera stands from the section's limit on a side.
int travel(Core &core, bool left) {
  const SectionCamera limits = SectionCamera::current(core);
  const int centre = -static_cast<std::int32_t>(core.mem_r32(kViewTranslation));
  return std::max(0, left ? centre - limits.minX : limits.maxX - centre);
}

// The columns past the 4:3 picture's edge, in order, that the model fills from top to bottom.
class Coverage {
public:
  explicit Coverage(bool left) : left_(left), rows_(kColumns) {}

  int filled(const std::vector<ModelPolygon> &polygons, const Camera &camera) {
    std::ranges::fill(rows_, Rows{});
    for (const ModelPolygon &polygon : polygons) {
      draw(polygon, camera);
    }
    int columns = 0;
    while (columns < kColumns && rows(static_cast<std::size_t>(columns)) >= kFullRows) {
      ++columns;
    }
    return columns;
  }

private:
  using Rows = std::array<std::uint64_t, (kRows + 63) / 64>;
  struct Screen {
    double x, y;
  };

  [[nodiscard]] int rows(std::size_t column) const {
    int count = 0;
    for (const std::uint64_t word : rows_[column]) {
      count += std::popcount(word);
    }
    return count;
  }

  void draw(const ModelPolygon &polygon, const Camera &camera) {
    std::array<std::array<double, 3>, 4> view{};
    const auto corners = static_cast<std::size_t>(polygon.corners);
    for (std::size_t n = 0; n < corners; ++n) {
      view.at(n) = camera.place(polygon.v.at(static_cast<std::size_t>(polygon.ring()[n])));
    }
    // The part past the near depth, on screen; x counts outwards from the 4:3 edge.
    std::array<Screen, 8> shape{};
    std::size_t size = 0;
    const auto add = [&](double x, double y, double z) {
      const double out = kFocal * x / z;
      const double half = MeshChunk::kGuestWidth / 2.0;
      shape.at(size++) = {left_ ? -out - half : out - half, kCentreY + (kFocal * y / z)};
    };
    for (std::size_t n = 0; n < corners; ++n) {
      const auto &a = view.at(n);
      const auto &b = view.at((n + 1) % corners);
      if (a[2] >= kNear) {
        add(a[0], a[1], a[2]);
      }
      if ((a[2] >= kNear) != (b[2] >= kNear)) {
        const double t = (kNear - a[2]) / (b[2] - a[2]);
        add(a[0] + ((b[0] - a[0]) * t), a[1] + ((b[1] - a[1]) * t), kNear);
      }
    }
    if (size < 3) {
      return;
    }
    const auto [least, most] = std::ranges::minmax(std::span(shape).first(size), std::ranges::less{}, &Screen::x);
    const int first = std::max(0, static_cast<int>(std::ceil(std::max(least.x, -1.0) - 0.5)));
    const int last = std::min(kColumns - 1, static_cast<int>(std::floor(std::min<double>(most.x, kColumns) - 0.5)));
    for (int column = first; column <= last; ++column) {
      fill(static_cast<std::size_t>(column), std::span(shape).first(size));
    }
  }

  // Marks the rows the convex `shape` covers at `column`'s middle.
  void fill(std::size_t column, std::span<const Screen> shape) {
    const double x = static_cast<double>(column) + 0.5;
    double top = kRows;
    double bottom = 0.0;
    for (std::size_t n = 0; n < shape.size(); ++n) {
      const Screen &a = shape[n];
      const Screen &b = shape[(n + 1) % shape.size()];
      if ((a.x <= x) == (b.x <= x)) {
        continue;
      }
      const double y = a.y + ((b.y - a.y) * (x - a.x) / (b.x - a.x));
      top = std::min(top, y);
      bottom = std::max(bottom, y);
    }
    const int from = std::max(0, static_cast<int>(std::floor(std::max(top, 0.0))));
    const int to = static_cast<int>(std::ceil(std::min<double>(bottom, kRows)));
    for (int row = from; row < to; ++row) {
      rows_[column].at(static_cast<std::size_t>(row) / 64) |= std::uint64_t{1} << (row % 64);
    }
  }

  bool left_;
  std::vector<Rows> rows_;
};

} // namespace

RoomView::End RoomView::measureEnd(Core &core, const std::vector<ModelPolygon> &polygons, bool left) {
  const SectionCamera limits = SectionCamera::current(core);
  Camera camera = Camera::read(core);
  const double inward = left ? -1.0 : 1.0;
  camera.translation[0] = -(left ? limits.minX : limits.maxX);
  Coverage coverage(left);
  End end{.measured = true, .stops = false, .columns = kColumns, .perUnit = 1.0};
  double height = 0.0;
  for (int n = 0; n < kHeights; ++n) {
    camera.translation[1] = -(limits.minY + ((limits.maxY - limits.minY) * n / (kHeights - 1.0)));
    const int columns = coverage.filled(polygons, camera);
    if (columns > 0 && columns < end.columns) {
      end.stops = true;
      end.columns = columns;
      height = camera.translation[1];
    }
  }
  if (end.stops) {
    camera.translation[0] += inward * kStep;
    camera.translation[1] = height;
    const int further = coverage.filled(polygons, camera);
    if (further < kColumns) {
      end.perUnit = std::clamp((further - end.columns) / kStep, 0.5, 1.5);
    }
  }
  return end;
}

void RoomView::measure(Core &core, std::uint32_t model) {
  Room room{.model = model, .place = core.mem_r32(DevWarp::kCurrentArea), .rotation = {}, .depth = 0};
  for (std::uint32_t n = 0; n < 9; ++n) {
    room.rotation.at(n) = static_cast<std::int16_t>(core.mem_r16(kViewCamera + (n * 2u)));
  }
  room.depth = static_cast<std::int32_t>(core.mem_r32(kViewTranslation + 8u));
  if (room != room_) {
    room_ = room; // measured once it stands still for a frame
    ends_ = {};
    return;
  }
  if (!followed(core)) {
    return;
  }
  std::optional<std::vector<ModelPolygon>> polygons;
  for (std::size_t side = 0; side < ends_.size(); ++side) {
    const bool left = side == 0;
    if (ends_.at(side).measured || travel(core, left) > kColumns) {
      continue;
    }
    if (!polygons) {
      polygons = ModelPolygon::read(core, model, 1).value_or(std::vector<ModelPolygon>{});
    }
    ends_.at(side) = measureEnd(core, *polygons, left);
    lucent::info("room-view",
                 "{} end of room model 0x{:08X}: {}",
                 left ? "left" : "right",
                 model,
                 ends_.at(side).stops ? lucent::format("filled {} columns past the 4:3 edge", ends_.at(side).columns)
                                      : std::string("does not stop the view"));
  }
}

HorizontalMargins RoomView::reach(Core &core) const {
  HorizontalMargins margins{.left = kUnboundedPicture, .right = kUnboundedPicture};
  if (!followed(core)) {
    return margins;
  }
  const AreaModelEnds &carried = context(core).areaModelEnds;
  const auto columns = [&](std::size_t side) {
    const End &end = ends_.at(side);
    return !end.stops || carried.carriesOn(side)
               ? kUnboundedPicture
               : static_cast<int>(end.columns + (travel(core, side == 0) * end.perUnit));
  };
  margins.left = columns(0);
  margins.right = columns(1);
  return margins;
}

} // namespace tomba1
