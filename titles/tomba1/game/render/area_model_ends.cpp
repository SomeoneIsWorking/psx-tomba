#include "area_model_ends.h"

#include "area_model_blocks.h"
#include "core.h"
#include "dev_warp.h"
#include "guest_memory_map.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <lucent/log.h>
#include <optional>
#include <span>

namespace tomba1 {
namespace {

// The current area's section, after its area word.
constexpr std::uint32_t kCurrentSection = DevWarp::kCurrentArea + 2u;

// The rooms whose ends were looked at: bit 0 the left end, bit 1 the right. Area 0 section 0 is the first field; its
// right end is the way on.
struct Room {
  std::uint16_t area;
  std::uint16_t section;
  std::uint8_t ends;
};
constexpr Room kRooms[] = {{0, 0, 1}};

// How far in from the end a polygon may start and still be looked at.
constexpr int kLookIn = 480;
// The longest piece: the GTE drops a polygon whose screen x overflows.
constexpr int kPiece = 40;
constexpr std::uint32_t kMaxQuads = 1400;
// Model units carried on per margin column, and past the deepest card (Tombi-Decomp's reach).
constexpr int kReachPerColumn = 3;
constexpr int kReachBase = 96;

// A model block: four record groups (flat triangles, flat quads, gouraud triangles, gouraud quads), each a count and
// its records, then four empty groups.
constexpr std::uint32_t kGroups = 4;
constexpr std::uint32_t kTrailingBytes = 16;
constexpr std::uint32_t kFlatQuadBytes = 40;
constexpr std::uint32_t kGouraudQuadBytes = 52;
constexpr std::uint32_t kEndBytes = kGroups * 4u + kMaxQuads * kGouraudQuadBytes + kTrailingBytes;
// The title data window holds the left end's block, then the right end's.
constexpr std::uint32_t kWindow = psx::kKseg0Base | psx::kExpansion1PhysicalBase;
// A record's command byte: a textured polygon, bit 3 a quad, bit 4 gouraud.
constexpr std::uint8_t kCommandMask = 0xE0u;
constexpr std::uint8_t kTexturedPolygon = 0x20u;
constexpr std::uint8_t kQuadBit = 0x08u;
constexpr std::uint8_t kGouraudBit = 0x10u;

struct Vertex {
  std::int16_t x, y, z;
  std::uint8_t u, v;
};

struct Polygon {
  std::uint16_t clut = 0, tpage = 0;
  std::uint8_t command = 0;
  int corners = 0;
  bool gouraud = false;
  std::uint32_t colour[4]{};
  Vertex v[4]{};
  int x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
  int u0 = 0, u1 = 0, v0 = 0, v1 = 0;
};

// Quads list their corners in strip order; this walks them round.
constexpr int kRing3[3] = {0, 1, 2};
constexpr int kRing4[4] = {0, 1, 3, 2};

const int *ring(const Polygon &p) {
  return p.corners == 4 ? kRing4 : kRing3;
}

// Every polygon of the model, x times `side` so the end is at the least x; nullopt when a record is not the
// model kind this reads.
std::optional<std::vector<Polygon>> parse(Core &core, std::uint32_t model, int side) {
  const std::uint32_t blocks = core.mem_r8(model);
  std::vector<Polygon> polygons;
  for (std::uint32_t block = 0; block < blocks; ++block) {
    std::uint32_t at = AreaModelList::block(core, model, block);
    for (std::uint32_t group = 0; group < kGroups; ++group) {
      const std::uint32_t count = core.mem_r32(at);
      at += 4u;
      const int corners = (group & 1u) != 0u ? 4 : 3;
      const bool gouraud = group >= 2u;
      if (count > 4000u) {
        return std::nullopt;
      }
      for (std::uint32_t record = 0; record < count; ++record) {
        Polygon q;
        q.clut = core.mem_r16(at);
        q.tpage = core.mem_r16(at + 2u);
        q.colour[0] = core.mem_r32(at + 4u);
        q.command = static_cast<std::uint8_t>(q.colour[0] >> 24);
        q.corners = corners;
        q.gouraud = gouraud;
        if (((q.command & kQuadBit) != 0) != (corners == 4) || ((q.command & kGouraudBit) != 0) != gouraud ||
            (q.command & kCommandMask) != kTexturedPolygon) {
          return std::nullopt;
        }
        at += 8u;
        for (int j = 1; j < corners; ++j) {
          if (gouraud) {
            q.colour[j] = core.mem_r32(at);
            at += 4u;
          } else {
            q.colour[j] = q.colour[0];
          }
        }
        q.x0 = q.y0 = q.z0 = q.u0 = q.v0 = 1 << 30;
        q.x1 = q.y1 = q.z1 = q.u1 = q.v1 = -(1 << 30);
        for (int j = 0; j < corners; ++j) {
          Vertex &v = q.v[j];
          const int x = static_cast<std::int16_t>(core.mem_r16(at));
          if (x < -16000 || x > 16000) {
            return std::nullopt;
          }
          v.x = static_cast<std::int16_t>(side * x);
          v.y = static_cast<std::int16_t>(core.mem_r16(at + 2u));
          v.z = static_cast<std::int16_t>(core.mem_r16(at + 4u));
          v.u = core.mem_r8(at + 6u);
          v.v = core.mem_r8(at + 7u);
          at += 8u;
          q.x0 = std::min<int>(q.x0, v.x);
          q.x1 = std::max<int>(q.x1, v.x);
          q.y0 = std::min<int>(q.y0, v.y);
          q.y1 = std::max<int>(q.y1, v.y);
          q.z0 = std::min<int>(q.z0, v.z);
          q.z1 = std::max<int>(q.z1, v.z);
          q.u0 = std::min<int>(q.u0, v.u);
          q.u1 = std::max<int>(q.u1, v.u);
          q.v0 = std::min<int>(q.v0, v.v);
          q.v1 = std::max<int>(q.v1, v.v);
        }
        polygons.push_back(q);
      }
    }
  }
  return polygons;
}

bool samePlace(const Vertex &a, const Vertex &b) {
  return a.x == b.x && a.y == b.y && a.z == b.z;
}

bool hasCorner(const Polygon &q, const Vertex &a) {
  return std::any_of(q.v, q.v + q.corners, [&](const Vertex &v) { return samePlace(v, a); });
}

// Another polygon uses at least half of this one's texture rectangle: a tile of the room.
bool textureReused(std::span<const Polygon> polygons, const Polygon &p) {
  const int area = (p.u1 - p.u0 + 1) * (p.v1 - p.v0 + 1);
  for (const Polygon &q : polygons) {
    if (&q == &p || q.tpage != p.tpage || q.clut != p.clut) {
      continue;
    }
    const int w = std::min(q.u1, p.u1) - std::max(q.u0, p.u0) + 1;
    const int h = std::min(q.v1, p.v1) - std::max(q.v0, p.v0) + 1;
    if (w > 0 && h > 0 && 2 * w * h >= area) {
      return true;
    }
  }
  return false;
}

// Polygons joined edge to edge from p towards the inside (its two innermost corners shared), p included; up to 3.
int chainLength(std::span<const Polygon> polygons, const Polygon *p) {
  int length = 1;
  while (length < 3) {
    const Vertex *inner[2]{};
    int innerCount = 0;
    for (int j = 0; j < p->corners; ++j) {
      if (p->v[j].x >= p->x1 - 1) {
        if (innerCount < 2) {
          inner[innerCount] = &p->v[j];
        }
        ++innerCount;
      }
    }
    if (innerCount != 2) {
      break;
    }
    const Polygon *next = nullptr;
    for (const Polygon &q : polygons) {
      if (&q != p && q.x1 > p->x1 && hasCorner(q, *inner[0]) && hasCorner(q, *inner[1])) {
        next = &q;
        break;
      }
    }
    if (next == nullptr) {
      break;
    }
    p = next;
    ++length;
  }
  return length;
}

// The u range of the tile p's texture belongs to: the joined ranges of the polygons of its page, palette and rows
// that share a texel column with it.
std::pair<int, int> tileRange(std::span<const Polygon> polygons, const Polygon &p) {
  int lo = p.u0;
  int hi = p.u1;
  const int rows = p.v1 - p.v0 + 1;
  for (bool grew = true; grew;) {
    grew = false;
    for (const Polygon &q : polygons) {
      if (q.tpage != p.tpage || q.clut != p.clut) {
        continue;
      }
      const int shared = std::min(q.v1, p.v1) - std::max(q.v0, p.v0) + 1;
      if (2 * shared < rows || q.u1 < lo || q.u0 > hi) {
        continue;
      }
      if (q.u0 < lo) {
        lo = q.u0;
        grew = true;
      }
      if (q.u1 > hi) {
        hi = q.u1;
        grew = true;
      }
    }
  }
  return {lo, hi};
}

// A free edge facing outwards: polygon, its ring edge, its x and z extent, and whether it bounds ground (1), ground
// with more ground further out (-1) or a card or riser (0).
struct Candidate {
  int polygon, edge, x0, x1, z0, z1, ground;
};

std::vector<Candidate> candidates(std::span<const Polygon> polygons) {
  int endX = 1 << 30;
  for (const Polygon &p : polygons) {
    endX = std::min(endX, p.x0);
  }
  std::vector<Candidate> found;
  for (std::size_t i = 0; i < polygons.size(); ++i) {
    const Polygon &p = polygons[i];
    if (p.x0 > endX + kLookIn) {
      continue;
    }
    const int *r = ring(p);
    const Vertex &r0 = p.v[r[0]];
    const Vertex &r1 = p.v[r[1]];
    const Vertex &r2 = p.v[r[2]];
    const long long ax = r1.x - r0.x, ay = r1.y - r0.y, az = r1.z - r0.z;
    const long long bx = r2.x - r0.x, by = r2.y - r0.y, bz = r2.z - r0.z;
    const long long nx = std::llabs(ay * bz - az * by);
    const long long ny = std::llabs(az * bx - ax * bz);
    const long long nz = std::llabs(ax * by - ay * bx);
    if (nx > ny && nx > nz) {
      continue; // faces sideways
    }
    const double nn = static_cast<double>(nx) * nx + static_cast<double>(ny) * ny + static_cast<double>(nz) * nz;
    const bool groundLike = 4.0 * static_cast<double>(ny) * static_cast<double>(ny) >= nn;
    bool checked = false;
    bool goesOn = false;
    for (int e = 0; e < p.corners; ++e) {
      const Vertex &a = p.v[r[e]];
      const Vertex &b = p.v[r[(e + 1) % p.corners]];
      const int dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
      const long long length2 = static_cast<long long>(dy) * dy + static_cast<long long>(dz) * dz;
      if (length2 == 0 || 4 * length2 < static_cast<long long>(dx) * dx) {
        continue; // runs along x: nothing to carry on
      }
      bool outward = true; // the rest of the polygon lies inwards of the edge
      for (int k = 0; k < p.corners && outward; ++k) {
        const Vertex &c = p.v[k];
        if (&c == &a || &c == &b) {
          continue;
        }
        const double t = std::clamp(
            (static_cast<double>(c.y - a.y) * dy + static_cast<double>(c.z - a.z) * dz) / static_cast<double>(length2),
            0.0, 1.0);
        if (c.x <= a.x + t * dx + 0.5) {
          outward = false;
        }
      }
      if (!outward) {
        continue;
      }
      const int ex0 = std::min<int>(a.x, b.x);
      const int ey0 = std::min<int>(a.y, b.y), ey1 = std::max<int>(a.y, b.y);
      const int ez0 = std::min<int>(a.z, b.z), ez1 = std::max<int>(a.z, b.z);
      // Something of the model further out at this depth and height.
      bool blocked = false;
      for (const Polygon &q : polygons) {
        if (&q == &p || q.x0 >= ex0 - 1 || q.y1 < ey0 - 4 || q.y0 > ey1 + 4) {
          continue;
        }
        if (ez0 == ez1) {
          blocked = q.z0 == q.z1 ? (q.z0 >= ez0 - 1 && q.z0 <= ez0 + 1) : (q.z0 <= ez0 && q.z1 >= ez0);
        } else {
          blocked = q.z0 == q.z1 ? (q.z0 > ez0 && q.z0 < ez1) : std::max(q.z0, ez0) < std::min(q.z1, ez1);
        }
        if (blocked) {
          break;
        }
      }
      if (blocked) {
        continue;
      }
      if (!checked) {
        checked = true;
        goesOn = textureReused(polygons, p) || (groundLike && chainLength(polygons, &p) >= 3);
      }
      if (!goesOn) {
        break;
      }
      found.push_back({static_cast<int>(i), e, ex0, std::max<int>(a.x, b.x), ez0, ez1, groundLike && ez1 > ez0 ? 1 : 0});
    }
  }
  // Where the room ends at each depth: the outermost ground edges (a ledge inside the room has the end's own ground
  // further out at its depth). Cards and risers count only at or past that line, so a house or tree standing inside
  // the 4:3 picture keeps its outline.
  for (Candidate &c : found) {
    if (c.ground == 0) {
      continue;
    }
    for (const Candidate &k : found) {
      if (&k != &c && k.ground != 0 && k.x0 < c.x0 - 8 && std::max(k.z0, c.z0) < std::min(k.z1, c.z1)) {
        c.ground = -1;
        break;
      }
    }
  }
  for (Candidate &c : found) {
    if (c.ground == 1) {
      continue;
    }
    if (c.ground == -1) {
      c.polygon = -1;
      continue;
    }
    int limit = -(1 << 30);
    int nearest = -(1 << 30);
    int best = 1 << 30;
    for (const Candidate &k : found) {
      if (k.ground != 1) {
        continue;
      }
      if (k.z0 - 64 <= c.z1 && k.z1 + 64 >= c.z0) {
        limit = std::max(limit, k.x1);
      }
      const int gap = c.z0 > k.z1 ? c.z0 - k.z1 : k.z0 > c.z1 ? k.z0 - c.z1 : 0;
      if (gap < best) {
        best = gap;
        nearest = k.x1;
      }
    }
    if (limit == -(1 << 30)) {
      limit = nearest;
    }
    if (limit == -(1 << 30) || c.x0 > limit + 16) {
      c.polygon = -1;
    }
  }
  return found;
}

// One corner of a carried-on quad: the edge corner e moved to x (end space) with texel u.
void putCorner(std::uint8_t *out, int side, float x, const Vertex &e, float u) {
  Vertex v = e;
  const int xi = static_cast<int>(std::lround(x));
  v.x = static_cast<std::int16_t>(side * xi);
  v.u = static_cast<std::uint8_t>(std::clamp(static_cast<int>(u + 0.5f), 0, 255));
  std::memcpy(out, &v, sizeof v);
}

void putWord(std::uint8_t *out, std::uint32_t word) {
  std::memcpy(out, &word, sizeof word);
}

} // namespace

void AreaModelEnds::build(Core &core, std::uint32_t model, int side, int reach, End &end) {
  end.quads = 0;
  const std::optional<std::vector<Polygon>> parsed = parse(core, model, side);
  if (!parsed || parsed->empty()) {
    lucent::warn("area-ends", "room model 0x{:08X} is not the block kind this carries on", model);
    return;
  }
  const std::vector<Polygon> &polygons = *parsed;
  std::vector<std::uint8_t> flat;
  std::vector<std::uint8_t> gouraud;
  std::vector<std::pair<Vertex, Vertex>> done;
  int edges = 0;
  for (const Candidate &c : candidates(polygons)) {
    if (c.polygon < 0) {
      continue;
    }
    const Polygon &p = polygons[static_cast<std::size_t>(c.polygon)];
    const int *r = ring(p);
    const int ia = r[c.edge];
    const int ib = r[(c.edge + 1) % p.corners];
    const Vertex &a = p.v[ia];
    const Vertex &b = p.v[ib];
    if (std::any_of(done.begin(), done.end(), [&](const auto &d) {
          return (samePlace(d.first, a) && samePlace(d.second, b)) || (samePlace(d.first, b) && samePlace(d.second, a));
        })) {
      continue;
    }
    done.emplace_back(a, b);
    // Texel density along x (texels per unit, signed) from the edge's neighbours round the ring.
    const Vertex &na = p.v[r[(c.edge + p.corners - 1) % p.corners]];
    const Vertex &nb = p.v[r[(c.edge + 2) % p.corners]];
    float rho = 0.0f;
    int samples = 0;
    if (na.x - a.x >= 1) {
      rho += static_cast<float>(na.u - a.u) / static_cast<float>(na.x - a.x);
      ++samples;
    }
    if (nb.x - b.x >= 1) {
      rho += static_cast<float>(nb.u - b.u) / static_cast<float>(nb.x - b.x);
      ++samples;
    }
    if (samples != 0) {
      rho /= static_cast<float>(samples);
    }
    const auto [t0, t1] = tileRange(polygons, p);
    // No usable tile: the edge's own texel column goes on.
    if (std::fabs(rho) < 0.01f || t1 - t0 < 4 || static_cast<float>(t1 - t0) / std::fabs(rho) < 8.0f) {
      rho = 0.0f;
    }
    float xa = a.x, xb = b.x, ua = a.u, ub = b.u;
    const float xEnd = std::min(xa, xb) - static_cast<float>(reach);
    const std::uint32_t ca = p.colour[p.gouraud ? ia : 0] & 0xFFFFFFu;
    const std::uint32_t cb = p.colour[p.gouraud ? ib : 0] & 0xFFFFFFu;
    ++edges;
    // Pieces of at most kPiece units, each ending where the tile wraps.
    for (int guard = 0; guard < 64; ++guard) {
      const float xl = std::min(xa, xb);
      if (xl <= xEnd + 0.5f) {
        break;
      }
      float nextX = xl - kPiece;
      float wrap = -1e9f;
      if (rho != 0.0f) {
        const float wa = rho > 0 ? xa - (ua - t0) / rho : xa - (t1 - ua) / -rho;
        const float wb = rho > 0 ? xb - (ub - t0) / rho : xb - (t1 - ub) / -rho;
        wrap = std::min(wa, wb);
        if (wrap > xl - 0.5f) { // at the tile's end already
          ua = ub = rho > 0 ? static_cast<float>(t1) : static_cast<float>(t0);
          continue;
        }
        nextX = std::max(nextX, wrap);
      }
      nextX = std::max(nextX, xEnd);
      float ua2 = ua, ub2 = ub;
      if (rho != 0.0f) {
        ua2 = std::clamp(ua - rho * (xa - nextX), static_cast<float>(t0), static_cast<float>(t1));
        ub2 = std::clamp(ub - rho * (xb - nextX), static_cast<float>(t0), static_cast<float>(t1));
      }
      if (end.quads >= kMaxQuads) {
        break;
      }
      // The quad on the far side of the edge, facing the same way: strip order b, a, b', a'.
      std::vector<std::uint8_t> &out = p.gouraud ? gouraud : flat;
      const std::size_t at = out.size();
      out.resize(at + (p.gouraud ? kGouraudQuadBytes : kFlatQuadBytes));
      std::uint8_t *d = out.data() + at;
      std::memcpy(d, &p.clut, 2);
      std::memcpy(d + 2, &p.tpage, 2);
      putWord(d + 4, cb | static_cast<std::uint32_t>(p.command | kQuadBit) << 24);
      std::uint8_t *corners = d + 8;
      if (p.gouraud) {
        putWord(d + 8, ca);
        putWord(d + 12, cb);
        putWord(d + 16, ca);
        corners = d + 20;
      }
      putCorner(corners, side, xb, b, ub);
      putCorner(corners + 8, side, xa, a, ua);
      putCorner(corners + 16, side, nextX, b, ub2);
      putCorner(corners + 24, side, nextX, a, ua2);
      ++end.quads;
      xa = xb = nextX;
      ua = ua2;
      ub = ub2;
      if (rho != 0.0f && nextX <= wrap + 0.01f) {
        ua = ub = rho > 0 ? static_cast<float>(t1) : static_cast<float>(t0);
      }
    }
  }
  if (core.titleData().empty()) {
    core.mapTitleData(2u * kEndBytes);
  }
  std::uint8_t *block = core.titleData().data() + (side > 0 ? 0u : kEndBytes);
  std::memset(block, 0, kEndBytes);
  const std::uint32_t flatCount = static_cast<std::uint32_t>(flat.size() / kFlatQuadBytes);
  const std::uint32_t gouraudCount = static_cast<std::uint32_t>(gouraud.size() / kGouraudQuadBytes);
  std::uint8_t *d = block + 4; // no flat triangles
  putWord(d, flatCount);
  std::memcpy(d + 4, flat.data(), flat.size());
  d += 4 + flat.size() + 4; // no gouraud triangles
  putWord(d, gouraudCount);
  std::memcpy(d + 4, gouraud.data(), gouraud.size());
  lucent::info("area-ends", "{} end of room model 0x{:08X}: {} polygons read, {} edges carried on {} units, {} quads",
               side > 0 ? "left" : "right", model, polygons.size(), edges, reach, end.quads);
}

void AreaModelEnds::list(Core &core, std::uint32_t model, const psx::present::HorizontalMargins &margins) {
  const std::uint16_t area = core.mem_r16(DevWarp::kCurrentArea);
  const std::uint16_t section = core.mem_r16(kCurrentSection);
  const auto room = std::find_if(std::begin(kRooms), std::end(kRooms),
                                 [&](const Room &r) { return r.area == area && r.section == section; });
  const std::uint32_t blocks = core.mem_r8(model);
  if (room == std::end(kRooms) || blocks < 2u) {
    return;
  }
  // The model's identity: its address, block offsets and its first block's head.
  std::uint64_t identity = 1469598103934665603ull ^ model;
  for (std::uint32_t index = 0; index < blocks; ++index) {
    identity = (identity ^ core.mem_r32(model + 4u + index * 4u)) * 1099511628211ull;
  }
  for (std::uint32_t at = 0; at < 64u; at += 4u) {
    identity = (identity ^ core.mem_r32(AreaModelList::block(core, model, 0) + at)) * 1099511628211ull;
  }
  for (int e = 0; e < 2; ++e) {
    const int margin = e == 0 ? margins.left : margins.right;
    if ((room->ends & (1u << e)) == 0u || margin <= 0) {
      continue;
    }
    // While one of the end's four outermost blocks is listed, all four (the link leaves the outermost out: the 4:3
    // camera never shows it) and the end's block.
    const std::uint32_t outer = std::min(blocks, 4u);
    bool near = false;
    for (std::uint32_t j = 0; j < outer && !near; ++j) {
      near = AreaModelList::listed(core, AreaModelList::block(core, model, e == 0 ? j : blocks - 1u - j));
    }
    if (!near) {
      continue;
    }
    const int reach = kReachPerColumn * margin + kReachBase;
    const std::uint64_t key = (identity ^ static_cast<std::uint64_t>(reach)) * 1099511628211ull;
    End &end = ends_[static_cast<std::size_t>(e)];
    if (end.key != key) {
      end.key = key;
      build(core, model, e == 0 ? 1 : -1, reach, end);
    }
    for (std::uint32_t j = 0; j < outer; ++j) {
      const std::uint32_t block = AreaModelList::block(core, model, e == 0 ? j : blocks - 1u - j);
      if (!AreaModelList::listed(core, block) && !AreaModelList::append(core, block)) {
        return;
      }
    }
    const std::uint32_t extra = kWindow + (e == 0 ? 0u : kEndBytes);
    if (end.quads != 0u && !AreaModelList::listed(core, extra) && !AreaModelList::append(core, extra)) {
      return;
    }
  }
}

} // namespace tomba1
