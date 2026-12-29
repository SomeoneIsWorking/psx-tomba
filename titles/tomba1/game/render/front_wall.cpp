#include "front_wall.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdlib>
#include <map>
#include <optional>
#include <vector>

namespace tomba1 {
namespace {

constexpr int kColumn = 48;  // a column's width, units
constexpr int kMoveX = 12;   // a corner moves up to this far along x,
constexpr int kMoveY = 16;   // and this far along y
constexpr int kMinEdge = 8;  // a shorter edge is no wall
constexpr int kEndSlack = 4; // the end line stands this near the model's end
constexpr int kMinTile = 16; // texels
// Texels per unit of the wall's own facets.
constexpr int kTexels = 9;
constexpr int kUnits = 16;

struct Point {
  int x, y, z;
};

// A free edge of the wall's end, y0 above y1.
struct Edge {
  int y0, z0, y1, z1;
  const ModelPolygon *polygon;
};

struct Tile {
  int u0 = 255, u1 = 0, v0 = 255, v1 = 0;

  bool usable() const {
    return u1 - u0 >= kMinTile && v1 - v0 >= kMinTile;
  }
};

std::uint32_t hash(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
  std::uint32_t h = a * 0x9E3779B1u + 0x7F4A7C15u;
  h ^= h >> 15;
  h = (h ^ b) * 0x85EBCA6Bu;
  h ^= h >> 13;
  h = (h ^ c) * 0xC2B2AE35u;
  h ^= h >> 16;
  h *= 0x27D4EB2Fu;
  return h ^ (h >> 15);
}

bool blended(const ModelPolygon &p) {
  return (p.command & ModelPolygon::kBlendBit) != 0;
}

// The sign of the polygon's winding on the wall's plane.
long winding(const Point &a, const Point &b, const Point &c) {
  return static_cast<long>(b.x - a.x) * (c.y - a.y) - static_cast<long>(b.y - a.y) * (c.x - a.x);
}

Point at(const ModelVertex &v) {
  return {v.x, v.y, v.z};
}

bool facesViewer(const ModelPolygon &p) {
  const Point a = at(p.v[0]);
  const Point b = at(p.v[1]);
  const Point c = at(p.v[2]);
  const long nx = std::labs(static_cast<long>(b.y - a.y) * (c.z - a.z) - static_cast<long>(b.z - a.z) * (c.y - a.y));
  const long ny = std::labs(static_cast<long>(b.z - a.z) * (c.x - a.x) - static_cast<long>(b.x - a.x) * (c.z - a.z));
  const long nz = std::labs(winding(a, b, c));
  return nz >= nx && nz >= ny;
}

class Wall {
public:
  Wall(std::span<const ModelPolygon> polygons, int side, ModelBlock &block)
      : polygons_(polygons), side_(side), block_(block) {}

  int carryOn(int reach) {
    if (!findEnd()) {
      return 0;
    }
    closeCorner();
    const int columns = (reach + kMoveX + kColumn - 1) / kColumn;
    for (std::size_t row = 0; row < edges_.size(); ++row) {
      for (int column = 0; column < columns; ++column) {
        cell(row, column);
      }
    }
    return facets_;
  }

private:
  bool shared(const ModelPolygon &owner, const ModelVertex &a, const ModelVertex &b) const {
    return std::ranges::any_of(polygons_, [&](const ModelPolygon &q) {
      return &q != &owner && !blended(q) && q.hasCorner(a) && q.hasCorner(b);
    });
  }

  // The vertical line at the model's end that carries the most free edges of facets facing the viewer; false when they
  // span less than half the model's height.
  bool findEnd() {
    int endX = INT_MAX;
    int top = INT_MAX;
    int bottom = INT_MIN;
    for (const ModelPolygon &p : polygons_) {
      if (!blended(p)) {
        endX = std::min(endX, p.x0);
        top = std::min(top, p.y0);
        bottom = std::max(bottom, p.y1);
      }
    }
    std::map<int, std::vector<Edge>> lines;
    for (const ModelPolygon &p : polygons_) {
      if (blended(p) || p.x0 > endX + kEndSlack || !facesViewer(p)) {
        continue;
      }
      const int *ring = p.ring();
      for (int e = 0; e < p.corners; ++e) {
        const ModelVertex &a = p.v[static_cast<std::size_t>(ring[e])];
        const ModelVertex &b = p.v[static_cast<std::size_t>(ring[(e + 1) % p.corners])];
        const int dy = std::abs(b.y - a.y);
        if (a.x != b.x || a.x != p.x0 || dy < kMinEdge || 2 * std::abs(b.z - a.z) > dy || shared(p, a, b)) {
          continue;
        }
        const ModelVertex &upper = a.y < b.y ? a : b;
        const ModelVertex &lower = a.y < b.y ? b : a;
        lines[a.x].push_back({.y0 = upper.y, .z0 = upper.z, .y1 = lower.y, .z1 = lower.z, .polygon = &p});
      }
    }
    int longest = 0;
    for (auto &[x, edges] : lines) {
      int span = 0;
      for (const Edge &edge : edges) {
        span += edge.y1 - edge.y0;
      }
      if (span > longest) {
        longest = span;
        endX_ = x;
        edges_ = edges;
      }
    }
    std::ranges::sort(edges_, std::ranges::less{}, &Edge::y0);
    bottom_ = bottom;
    return longest > 0 && 2 * longest >= bottom - top;
  }

  // Where the end line stops short of the model's bottom at a cut corner (a slanting edge from there inwards to it),
  // the corner is closed with one facet and the line goes on to the bottom.
  void closeCorner() {
    const Edge last = edges_.back();
    if (bottom_ - last.y1 < kMinEdge) {
      return;
    }
    const ModelVertex end{
        static_cast<std::int16_t>(endX_), static_cast<std::int16_t>(last.y1), static_cast<std::int16_t>(last.z1), 0, 0};
    for (const ModelPolygon &p : polygons_) {
      if (blended(p) || !p.hasCorner(end)) {
        continue;
      }
      for (int j = 0; j < p.corners; ++j) {
        const ModelVertex &foot = p.v[static_cast<std::size_t>(j)];
        if (foot.y != bottom_ || shared(p, end, foot)) {
          continue;
        }
        const Point corner{endX_, foot.y, foot.z};
        const std::array<Point, 3> gap{at(end), at(foot), corner};
        facet(gap, p, winding(at(p.v[0]), at(p.v[1]), at(p.v[2])), hash(row(last.y1), 5u, salt()));
        edges_.push_back({.y0 = last.y1, .z0 = last.z1, .y1 = corner.y, .z1 = corner.z, .polygon = &p});
        return;
      }
    }
  }

  static std::uint32_t row(int y) {
    return static_cast<std::uint32_t>(y + 4096);
  }
  std::uint32_t salt() const {
    return static_cast<std::uint32_t>(side_ + 2);
  }

  // Two edges, one under the other, of the same wall.
  static bool sameRun(const Edge &upper, const Edge &lower) {
    return upper.y1 == lower.y0 && std::abs(upper.z1 - lower.z0) < 24;
  }

  // How far the line between edges `upper` and the next may move: a quarter of the shorter, none at a run's end.
  int freedom(std::ptrdiff_t upper) const {
    const auto next = static_cast<std::size_t>(upper + 1);
    if (upper < 0 || next >= edges_.size() || !sameRun(edges_[next - 1], edges_[next])) {
      return 0;
    }
    const Edge &a = edges_[next - 1];
    const Edge &b = edges_[next];
    return std::min(std::min(a.y1 - a.y0, b.y1 - b.y0) / 4, kMoveY);
  }

  // The corner of height y on column line `line` outwards; line 0 is the end itself.
  Point corner(int y, int z, int line, int freedomY) const {
    if (line == 0) {
      return {endX_, y, z};
    }
    const std::uint32_t h = hash(row(y), static_cast<std::uint32_t>(line), salt());
    const int dx = static_cast<int>(h & 0xFFu) % (2 * kMoveX + 1) - kMoveX;
    const int dy = freedomY == 0 ? 0 : static_cast<int>((h >> 8) & 0xFFu) % (2 * freedomY + 1) - freedomY;
    return {endX_ - (line * kColumn + dx), y + dy, z};
  }

  // A facet of the wall's end near edge `index` to take a colour from, of the same run: the light changes along it.
  const ModelPolygon &near(std::size_t index, std::uint32_t h) const {
    std::size_t low = index;
    std::size_t high = index;
    while (low > 0 && sameRun(edges_[low - 1], edges_[low])) {
      --low;
    }
    while (high + 1 < edges_.size() && sameRun(edges_[high], edges_[high + 1])) {
      ++high;
    }
    const auto wanted = static_cast<std::ptrdiff_t>(index) + static_cast<std::ptrdiff_t>(h % 5u) - 2;
    return *edges_[static_cast<std::size_t>(
                       std::clamp(wanted, static_cast<std::ptrdiff_t>(low), static_cast<std::ptrdiff_t>(high)))]
                .polygon;
  }

  // The cell of edge `index` and `column`: a quad, or two triangles cut either way.
  void cell(std::size_t index, int column) {
    const Edge &edge = edges_[index];
    const ModelPolygon &own = *edge.polygon;
    const long wind = winding(at(own.v[0]), at(own.v[1]), at(own.v[2]));
    const int above = freedom(static_cast<std::ptrdiff_t>(index) - 1);
    const int below = freedom(static_cast<std::ptrdiff_t>(index));
    const Point p00 = corner(edge.y0, edge.z0, column, above);
    const Point p10 = corner(edge.y1, edge.z1, column, below);
    const Point p01 = corner(edge.y0, edge.z0, column + 1, above);
    const Point p11 = corner(edge.y1, edge.z1, column + 1, below);
    const std::uint32_t h = hash(row(edge.y0), static_cast<std::uint32_t>(column + 64), salt());
    const std::uint32_t other = hash(h, 2u, 91u);
    const ModelPolygon &inner = column == 0 ? own : near(index, hash(h, 1u, 77u));
    const ModelPolygon &outer = near(index, other);
    switch (h & 3u) {
    case 2:
      facet(std::array{p00, p10, p11}, inner, wind, h);
      facet(std::array{p00, p11, p01}, outer, wind, other);
      break;
    case 3:
      facet(std::array{p00, p10, p01}, inner, wind, h);
      facet(std::array{p10, p11, p01}, outer, wind, other);
      break;
    default:
      facet(std::array{p00, p10, p01, p11}, inner, wind, h);
      break;
    }
  }

  // The texel box of the polygons of `like`'s page and palette.
  Tile tileOf(const ModelPolygon &like) const {
    Tile tile;
    for (const ModelPolygon &p : polygons_) {
      if (p.tpage == like.tpage && p.clut == like.clut) {
        tile = {.u0 = std::min(tile.u0, p.u0),
                .u1 = std::max(tile.u1, p.u1),
                .v0 = std::min(tile.v0, p.v0),
                .v1 = std::max(tile.v1, p.v1)};
      }
    }
    return tile;
  }

  // One facet in `like`'s colour and stone, wound as `wind`, on its own piece of the tile, turned a quarter or not.
  template <std::size_t Count>
  void facet(std::array<Point, Count> corners, const ModelPolygon &like, long wind, std::uint32_t seed) {
    const Tile tile = tileOf(like);
    if (!tile.usable()) {
      return;
    }
    if ((winding(corners[0], corners[1], corners[2]) < 0) != (wind < 0)) {
      if constexpr (Count == 4) {
        std::swap(corners[0], corners[1]);
        std::swap(corners[2], corners[3]);
      } else {
        std::swap(corners[1], corners[2]);
      }
    }
    const auto [x0, x1] = std::ranges::minmax(corners, std::ranges::less{}, &Point::x);
    const auto [y0, y1] = std::ranges::minmax(corners, std::ranges::less{}, &Point::y);
    const int tileU = tile.u1 - tile.u0;
    const int tileV = tile.v1 - tile.v0;
    const int spanX = (x1.x - x0.x) * kTexels / kUnits;
    const int spanY = (y1.y - y0.y) * kTexels / kUnits;
    const bool fits = spanX <= tileU && spanY <= tileV;
    const bool fitsTurned = spanY <= tileU && spanX <= tileV;
    const bool turned = fitsTurned && (!fits || (seed & 0x10u) != 0);
    const int spanU = std::min(turned ? spanY : spanX, tileU);
    const int spanV = std::min(turned ? spanX : spanY, tileV);
    const auto piece = [&](std::uint32_t salted, int place, int room) {
      return static_cast<int>(hash(seed, salted, row(place)) % static_cast<std::uint32_t>(room + 1));
    };
    const int u = tile.u0 + piece(11u, x0.x, tileU - spanU);
    const int v = tile.v0 + piece(23u, y0.y, tileV - spanV);

    ModelPolygon out;
    out.clut = like.clut;
    out.tpage = like.tpage;
    out.corners = static_cast<int>(Count);
    out.gouraud = like.gouraud;
    out.command = static_cast<std::uint8_t>((like.command & ~ModelPolygon::kQuadBit) |
                                            (Count == 4 ? ModelPolygon::kQuadBit : 0u));
    out.colour.fill(like.colour[0]);
    for (std::size_t j = 0; j < Count; ++j) {
      const Point &p = corners[j];
      const int alongX = (p.x - x0.x) * kTexels / kUnits;
      const int alongY = (p.y - y0.y) * kTexels / kUnits;
      out.v[j] = {static_cast<std::int16_t>(p.x),
                  static_cast<std::int16_t>(p.y),
                  static_cast<std::int16_t>(p.z),
                  static_cast<std::uint8_t>(u + std::min(turned ? alongY : alongX, spanU)),
                  static_cast<std::uint8_t>(v + std::min(turned ? alongX : alongY, spanV))};
    }
    block_.add(out, side_);
    ++facets_;
  }

  std::span<const ModelPolygon> polygons_;
  int side_;
  ModelBlock &block_;
  int endX_ = 0;
  int bottom_ = 0;
  std::vector<Edge> edges_;
  int facets_ = 0;
};

} // namespace

int FrontWall::carryOn(std::span<const ModelPolygon> polygons, int reach, int side, ModelBlock &block) {
  return Wall(polygons, side, block).carryOn(reach);
}

} // namespace tomba1
