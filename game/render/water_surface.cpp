// game/render/water_surface.cpp — WaterSurface. See water_surface.h.
#include "water_surface.h"

#include "core.h"
#include "frame/image_residency.h"
#include "gp0_primitive_decode.h"
#include "guest_ordering_table.h"
#include "overlay_ground_gt3gt4.h"
#include "view_clip.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <string_view>

namespace tomba::render {
namespace {

struct Surface {
  std::string_view image;
  std::uint32_t code; // resident while `image` holds it
  std::uint16_t clut;
  std::uint16_t page;
};
// A00's sea and the town's upper pool (tomba2-decomp docs/notes/water-surfaces.md).
constexpr std::array kSurfaces{
    Surface{.image = "A00", .code = OverlayGroundGt3Gt4::kEntityLoop, .clut = 0x3AFFu, .page = 0x002Fu},
    Surface{.image = "A00", .code = OverlayGroundGt3Gt4::kEntityLoop, .clut = 0x38FFu, .page = 0x002Fu},
};

// Cells along each record edge: neighbours split a shared edge at the same points, so the lattice has no cracks.
constexpr int kCells = 8;
constexpr int kLatticeCorners = (kCells + 1) * (kCells + 1);

// A wave of the swell: world units, radians per world unit along x and z, and its period in frame ticks, a divisor
// of the u16 tick's wrap rounded so the phase carries over it.
struct Wave {
  double amplitude;
  double wavelength;
  double heading; // radians from +x toward +z
  double periodTicks;
};
// The shortest wavelength spans at least four of the largest records' cells (1156 units over kCells).
constexpr std::array kWaves{
    Wave{.amplitude = 10.0, .wavelength = 1400.0, .heading = 0.35, .periodTicks = 180.0},
    Wave{.amplitude = 7.0, .wavelength = 900.0, .heading = 1.9, .periodTicks = 140.0},
    Wave{.amplitude = 5.0, .wavelength = 620.0, .heading = -1.1, .periodTicks = 110.0},
};
// Slope light: a corner's shade gains this times the swell's slope toward the light, which averages to none.
constexpr double kSlopeLight = 3.5;
constexpr std::array<double, 2> kLightHeading{0.6, 0.8};
// The shade at which a record's water is whole; a corner fading to 0 pins the swell to the rim.
constexpr double kFullShade = 128.0;
constexpr double kTickWrap = 65536.0;

constexpr std::uint32_t kGt3Words = 9u;
constexpr std::uint32_t kGt4Words = 12u;

struct Swell {
  double height;
  double slopeLight; // the slope's share along kLightHeading
};

Swell swell(double x, double z, double ticks) {
  Swell out{0.0, 0.0};
  for (const Wave &wave : kWaves) {
    const double k = 2.0 * std::numbers::pi / wave.wavelength;
    const double kx = k * std::cos(wave.heading);
    const double kz = k * std::sin(wave.heading);
    const double omega = 2.0 * std::numbers::pi * std::round(kTickWrap / wave.periodTicks) / kTickWrap;
    const double phase = kx * x + kz * z - omega * ticks;
    out.height += wave.amplitude * std::sin(phase);
    out.slopeLight += wave.amplitude * std::cos(phase) * (kx * kLightHeading[0] + kz * kLightHeading[1]);
  }
  return out;
}

// A lattice corner as a packet carries it.
struct Corner {
  psx::gte::ProjectedVertex vertex;
  std::uint32_t rgb;
  std::uint32_t uv;
  bool valid;
};

// The packet sink of the record's own packet in guest memory.
class GuestPacket {
public:
  GuestPacket(const psx::present::EmitMemory &memory, std::uint32_t packet) : memory_(memory), packet_(packet) {}
  void store(std::size_t index, std::uint32_t word) const {
    memory_.mem_w32(packet_ + 4u + static_cast<std::uint32_t>(index * 4u), word);
  }
  void storeVertex(std::size_t index, const psx::gte::ProjectedVertex &vertex) const {
    memory_.storeVertex(packet_ + 4u + static_cast<std::uint32_t>(index * 4u), vertex);
  }

private:
  const psx::present::EmitMemory &memory_;
  std::uint32_t packet_;
};

class Lattice {
public:
  Lattice(const psx::present::EmitMemory &memory, const WaterSurface::Draw &draw, double ticks)
      : memory_(memory), core_(memory.core()), draw_(draw),
        record_(OverlayGroundGt3Gt4::record(memory, draw.record, draw.quad)),
        projection_(ViewClip::Projection::read(core_.gte())), pose_(ViewClip::Pose::read(core_.gte())), ticks_(ticks) {
    const std::uint32_t head = memory.mem_r32(draw.packet + 4u);
    code_ = head & 0xFF000000u;
    clut_ = memory.mem_r32(draw.packet + 12u) & 0xFFFF0000u;
    page_ = memory.mem_r32(draw.packet + 24u) & 0xFFFF0000u;
    root_ = OrderingTable(memory, draw.ot).slot(OrderingTable::kFarthestBucket);
  }

  // GT4: corner (i, j) i of the way from corner 0 to 1 and j from 0 to 2, in kCells steps.
  void quads() {
    std::array<Corner, kLatticeCorners> at{};
    for (int j = 0; j <= kCells; ++j) {
      const double t = static_cast<double>(j) / kCells;
      for (int i = 0; i <= kCells; ++i) {
        const double s = static_cast<double>(i) / kCells;
        at[index(i, j)] = corner({(1.0 - s) * (1.0 - t), s * (1.0 - t), (1.0 - s) * t, s * t});
      }
    }
    for (int j = 0; j < kCells; ++j) {
      for (int i = 0; i < kCells; ++i) {
        emit<kGt4Words>({&at[index(i, j)], &at[index(i + 1, j)], &at[index(i, j + 1)], &at[index(i + 1, j + 1)]});
      }
    }
  }

  // GT3: corner (i, j) i of the way from corner 0 to 1 and j from 0 to 2, i + j at most kCells.
  void triangles() {
    std::array<Corner, kLatticeCorners> at{};
    for (int j = 0; j <= kCells; ++j) {
      for (int i = 0; i + j <= kCells; ++i) {
        const double a = static_cast<double>(i) / kCells;
        const double b = static_cast<double>(j) / kCells;
        at[index(i, j)] = corner({static_cast<double>(kCells - i - j) / kCells, a, b, 0.0});
      }
    }
    for (int j = 0; j < kCells; ++j) {
      for (int i = 0; i + j < kCells; ++i) {
        emit<kGt3Words>({&at[index(i, j)], &at[index(i + 1, j)], &at[index(i, j + 1)]});
        if (i + j + 1 < kCells) {
          emit<kGt3Words>({&at[index(i + 1, j)], &at[index(i + 1, j + 1)], &at[index(i, j + 1)]});
        }
      }
    }
  }

private:
  static std::size_t index(int i, int j) {
    return static_cast<std::size_t>((j * (kCells + 1)) + i);
  }

  // The corners weighted in packet order; a weight of 0 adds an exact 0, so an edge's points are its two corners'.
  template <typename Field> [[nodiscard]] double blend(const std::array<double, 4> &weight, Field field) const {
    double sum = 0.0;
    for (std::size_t n = 0; n < static_cast<std::size_t>(record_.corners); ++n) {
      sum += weight[n] * field(record_.corner[n]);
    }
    return sum;
  }

  [[nodiscard]] Corner corner(const std::array<double, 4> &weight) const {
    using RecordCorner = OverlayGroundGt3Gt4::RecordCorner;
    const auto channel = [&](std::uint32_t shift) {
      return blend(weight, [shift](const RecordCorner &c) {
        return static_cast<double>((c.rgb >> shift) & 0xFFu);
      });
    };
    const double x = blend(weight, [](const RecordCorner &c) {
      return static_cast<double>(c.x);
    });
    const double y = blend(weight, [](const RecordCorner &c) {
      return static_cast<double>(c.y);
    });
    const double z = blend(weight, [](const RecordCorner &c) {
      return static_cast<double>(c.z);
    });
    const double u = blend(weight, [](const RecordCorner &c) {
      return static_cast<double>(c.uv & 0xFFu);
    });
    const double v = blend(weight, [](const RecordCorner &c) {
      return static_cast<double>(c.uv >> 8u);
    });
    const std::array<double, 3> rgb{channel(0u), channel(8u), channel(16u)};
    const double pin = std::clamp((rgb[0] + rgb[1] + rgb[2]) / (3.0 * kFullShade), 0.0, 1.0);
    const Swell at = swell(x, z, ticks_);
    const double light = 1.0 + kSlopeLight * at.slopeLight;

    // World Y points down: the swell rises toward -Y.
    std::array<ClipPoint, 1> point{{{x, y - at.height * pin, z, u, v, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}}};
    ViewClip::placeExact(pose_, point);
    Corner out{};
    out.valid = point[0].viewZ >= projection_.h / 2.0;
    const ViewClip::Screen screen = ViewClip::screen(projection_, point[0]);
    out.vertex = psx::gte::ProjectedVertex::nearest(
        {static_cast<float>(screen.x), static_cast<float>(screen.y), static_cast<float>(point[0].viewZ), 0.0f, 0u});
    const auto byte = [](double value) {
      return static_cast<std::uint32_t>(std::clamp(std::lround(value), 0L, 255L));
    };
    out.rgb = byte(rgb[0] * light) | (byte(rgb[1] * light) << 8u) | (byte(rgb[2] * light) << 16u);
    out.uv = byte(u) | (byte(v) << 8u);
    return out;
  }

  // A cell's packet: the record's own first, then each after it in the record's slot.
  template <std::uint32_t Words> void emit(const std::array<const Corner *, Words / 3> &corners) {
    if (!std::ranges::all_of(corners, [](const Corner *c) {
          return c->valid;
        })) {
      return;
    }
    const auto fill = [&](auto &sink) {
      for (std::size_t n = 0; n < corners.size(); ++n) {
        const Corner &c = *corners[n];
        const std::uint32_t attribute = n == 0 ? clut_ : n == 1 ? page_ : 0u;
        sink.store(n * 3, c.rgb | (n == 0 ? code_ : 0u));
        sink.storeVertex((n * 3) + 1, c.vertex);
        sink.store((n * 3) + 2, c.uv | attribute);
      }
    };
    if (!ownPacketUsed_) {
      GuestPacket own(memory_, draw_.packet);
      fill(own);
      ownPacketUsed_ = true;
      return;
    }
    psx::gpu::PacketBuffer<Words> packet;
    fill(packet);
    core_.hostPackets.insertAfter(core_, root_, draw_.packet, packet.view(), OverlayGroundGt3Gt4::kEntityLoop);
  }

  const psx::present::EmitMemory &memory_;
  Core &core_;
  const WaterSurface::Draw &draw_;
  OverlayGroundGt3Gt4::Record record_;
  ViewClip::Projection projection_;
  ViewClip::Pose pose_;
  double ticks_;
  std::uint32_t code_ = 0;
  std::uint32_t clut_ = 0;
  std::uint32_t page_ = 0;
  std::uint32_t root_ = 0;
  bool ownPacketUsed_ = false;
};

} // namespace

bool WaterSurface::isSurface(const psx::present::EmitMemory &memory, std::uint32_t record) {
  const std::uint16_t clut = memory.mem_r16(record + 10u);
  const std::uint16_t page = memory.mem_r16(record + 14u);
  return std::ranges::any_of(kSurfaces, [&](const Surface &surface) {
    return surface.clut == clut && surface.page == page && imageHolds(memory.core(), surface.code, surface.image);
  });
}

void WaterSurface::draw(const psx::present::EmitMemory &memory, const Draw &draw) {
  Lattice lattice(memory, draw, clock_.ticks(memory.core()));
  if (draw.quad) {
    lattice.quads();
  } else {
    lattice.triangles();
  }
}

} // namespace tomba::render
