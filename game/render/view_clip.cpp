// game/render/view_clip.cpp — ViewClip. See view_clip.h.
#include "view_clip.h"

#include "core.h"
#include "gte_control.h"
#include "gte_registers.h"
#include "horizontal_visibility_cull.h"

#include <lucent/log.h>

#include <algorithm>
#include <cstdlib>

namespace tomba::render {
namespace {

double signedControl(psx::cpu::Gte &gte, std::uint32_t reg) {
  return static_cast<double>(static_cast<std::int32_t>(gte.readControl(reg)));
}

// The five bounds of the visible view, each a plane through the eye: screen x = ofx + h * viewX / viewZ, and y
// likewise. A point is inside a bound where its value is not negative.
class Bounds {
public:
  static constexpr std::size_t kPlanes = 5;

  Bounds(const ViewClip::Projection &projection, ViewClip::Columns columns, double nearest)
      : h_(projection.h), ofx_(projection.ofx), ofy_(projection.ofy), nearest_(projection.h * nearest),
        columns_(columns) {}

  [[nodiscard]] double at(std::size_t plane, const ClipPoint &p) const {
    constexpr double kRows = horizontal_cull::kGuestFrameHeight;
    switch (plane) {
    case 0:
      return p.viewZ - nearest_;
    case 1:
      return h_ * p.viewX + (ofx_ - columns_.left) * p.viewZ;
    case 2:
      return (columns_.right - ofx_) * p.viewZ - h_ * p.viewX;
    case 3:
      return h_ * p.viewY + ofy_ * p.viewZ;
    default:
      return (kRows - ofy_) * p.viewZ - h_ * p.viewY;
    }
  }

  // Whether every one of `points` is outside one plane, where a cut keeps nothing of any polygon among them.
  [[nodiscard]] bool outside(std::span<const ClipPoint> points) const {
    for (std::size_t plane = 0; plane < kPlanes; ++plane) {
      if (std::ranges::all_of(points, [&](const ClipPoint &p) {
            return at(plane, p) < 0.0;
          })) {
        return true;
      }
    }
    return false;
  }

private:
  double h_;
  double ofx_;
  double ofy_;
  double nearest_;
  ViewClip::Columns columns_;
};

// The part of `polygon` inside `plane` into `out`; false, with `out` untouched, when all of it is inside.
bool cut(const ClipPolygon &polygon, const Bounds &bounds, std::size_t plane, ClipPolygon &out) {
  std::array<double, ClipPolygon::kCapacity> inside{};
  bool whole = true;
  for (std::size_t i = 0; i < polygon.size(); ++i) {
    inside[i] = bounds.at(plane, polygon[i]);
    whole = whole && inside[i] >= 0.0;
  }
  if (whole) {
    return false;
  }
  out.clear();
  for (std::size_t i = 0; i < polygon.size(); ++i) {
    const std::size_t next = (i + 1) % polygon.size();
    const ClipPoint &a = polygon[i];
    const double da = inside[i];
    const double db = inside[next];
    if (da >= 0.0) {
      out.push(a);
    }
    if ((da >= 0.0) != (db >= 0.0)) {
      out.push(a.toward(polygon[next], da / (da - db)));
    }
  }
  return true;
}

} // namespace

ClipPoint ClipPoint::toward(const ClipPoint &to, double t) const {
  const auto lerp = [t](double from, double end) {
    return from + (end - from) * t;
  };
  return {lerp(x, to.x),
          lerp(y, to.y),
          lerp(z, to.z),
          lerp(u, to.u),
          lerp(v, to.v),
          lerp(r, to.r),
          lerp(g, to.g),
          lerp(b, to.b),
          lerp(viewX, to.viewX),
          lerp(viewY, to.viewY),
          lerp(viewZ, to.viewZ)};
}

ClipPolygon::ClipPolygon() = default;

ClipPolygon::ClipPolygon(std::initializer_list<ClipPoint> points) {
  for (const ClipPoint &p : points) {
    push(p);
  }
}

ClipPolygon::ClipPolygon(const ClipPolygon &other) : size_(other.size_) {
  std::copy_n(other.points_.begin(), size_, points_.begin());
}

ClipPolygon &ClipPolygon::operator=(const ClipPolygon &other) {
  size_ = other.size_;
  std::copy_n(other.points_.begin(), size_, points_.begin());
  return *this;
}

void ClipPolygon::push(const ClipPoint &point) {
  if (size_ == kCapacity) {
    lucent::error("viewclip", "a clipped polygon passed {} points; its input was not convex", kCapacity);
    std::abort();
  }
  points_[size_++] = point;
}

ViewClip::Projection ViewClip::Projection::read(psx::cpu::Gte &gte) {
  return {.h = static_cast<double>(gte.readControl(psx::gte::kH) & 0xFFFFu),
          .ofx = signedControl(gte, psx::gte::kOfx) / 65536.0,
          .ofy = signedControl(gte, psx::gte::kOfy) / 65536.0};
}

ViewClip::Pose ViewClip::Pose::read(psx::cpu::Gte &gte) {
  return {.rotation = psx::present::rotationMatrix(gte.storeRotation()),
          .translation = {signedControl(gte, psx::gte::kTranslationX),
                          signedControl(gte, psx::gte::kTranslationX + 1),
                          signedControl(gte, psx::gte::kTranslationX + 2)}};
}

ClipPolygon ViewClip::place(psx::cpu::Gte &gte, std::span<const ModelPoint> corners) {
  ClipPolygon polygon;
  for (const ModelPoint &c : corners) {
    gte.writeData(psx::gte::kVxy0,
                  (static_cast<std::uint32_t>(static_cast<std::uint16_t>(c.y)) << 16) |
                      static_cast<std::uint16_t>(c.x));
    gte.writeData(psx::gte::kVz0, static_cast<std::uint16_t>(c.z));
    gte.execute(psx::gte::kRtps);
    const auto view = [&gte](std::uint32_t reg) {
      return static_cast<double>(static_cast<std::int32_t>(gte.readData(reg)));
    };
    polygon.push({double(c.x),
                  double(c.y),
                  double(c.z),
                  double(c.u),
                  double(c.v),
                  double(c.r),
                  double(c.g),
                  double(c.b),
                  view(psx::gte::kMac1),
                  view(psx::gte::kMac2),
                  view(psx::gte::kMac3)});
  }
  return polygon;
}

void ViewClip::placeExact(const Pose &pose, std::span<ClipPoint> points) {
  const lucent::rotation::Matrix3 &r = pose.rotation;
  const std::array<double, 3> &t = pose.translation;
  for (ClipPoint &p : points) {
    const auto row = [&](std::size_t i) {
      return r[i][0] * p.x + r[i][1] * p.y + r[i][2] * p.z + t[i];
    };
    p.viewX = row(0);
    p.viewY = row(1);
    p.viewZ = row(2);
  }
}

ViewClip::Screen ViewClip::screen(const Projection &projection, const ClipPoint &point) {
  return {.x = projection.ofx + projection.h * point.viewX / point.viewZ,
          .y = projection.ofy + projection.h * point.viewY / point.viewZ};
}

bool ViewClip::outside(const Projection &projection, std::span<const ClipPoint> points, Columns columns) {
  return Bounds(projection, columns, kGteNearest).outside(points);
}

ClipPolygon
ViewClip::visible(const Projection &projection, const ClipPolygon &polygon, Columns columns, double nearest) {
  const Bounds bounds(projection, columns, nearest);
  if (bounds.outside(polygon.points())) {
    return {};
  }
  std::array<ClipPolygon, 2> buffers{polygon, {}};
  std::size_t held = 0;
  for (std::size_t plane = 0; plane < Bounds::kPlanes; ++plane) {
    if (cut(buffers[held], bounds, plane, buffers[1 - held])) {
      held = 1 - held;
    }
    if (buffers[held].empty()) {
      return {};
    }
  }
  return buffers[held];
}

} // namespace tomba::render
