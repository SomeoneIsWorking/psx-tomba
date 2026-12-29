// game/render/view_clip.h — the part of a model polygon the GTE can project exactly, cut in view space.
#pragma once

#include <lucent/rotation.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>

namespace psx::cpu {
class Gte;
} // namespace psx::cpu

namespace tomba::render {

// A model point with what a packet carries at it and its place in view space.
struct ClipPoint {
  double x, y, z;
  double u, v, r, g, b;
  double viewX, viewY, viewZ;

  // The point `t` of the way to `to`; every field is linear in model space.
  [[nodiscard]] ClipPoint toward(const ClipPoint &to, double t) const;
};

// A model corner as the ground emitters carry it.
struct ModelPoint {
  std::int16_t x, y, z;
  std::uint8_t u, v, r, g, b;
};

// A convex polygon of at most kCapacity points, held in place: four corners gain at most one point per cut.
class ClipPolygon {
public:
  static constexpr std::size_t kCapacity = 16;

  // Out of line, so a value-initialized polygon leaves its unused points unwritten.
  ClipPolygon();
  ClipPolygon(std::initializer_list<ClipPoint> points);
  // Copies only the points held.
  ClipPolygon(const ClipPolygon &other);
  ClipPolygon &operator=(const ClipPolygon &other);
  ~ClipPolygon() = default;

  void push(const ClipPoint &point);
  void clear() {
    size_ = 0;
  }
  [[nodiscard]] std::size_t size() const {
    return size_;
  }
  [[nodiscard]] bool empty() const {
    return size_ == 0;
  }
  [[nodiscard]] ClipPoint &operator[](std::size_t i) {
    return points_[i];
  }
  [[nodiscard]] const ClipPoint &operator[](std::size_t i) const {
    return points_[i];
  }
  [[nodiscard]] std::span<ClipPoint> points() {
    return {points_.data(), size_};
  }
  [[nodiscard]] std::span<const ClipPoint> points() const {
    return {points_.data(), size_};
  }

private:
  std::array<ClipPoint, kCapacity> points_;
  std::size_t size_ = 0;
};

class ViewClip {
public:
  // Screen columns [left, right) and the guest's rows; the GTE holds the view.
  struct Columns {
    double left;
    double right;
  };
  // The GTE's projection: focal length H and the screen offset, read once per draw.
  struct Projection {
    double h;
    double ofx;
    double ofy;
    static Projection read(psx::cpu::Gte &gte);
  };
  // The GTE's rotation and translation in double, read once per draw.
  struct Pose {
    lucent::rotation::Matrix3 rotation;
    std::array<double, 3> translation;
    static Pose read(psx::cpu::Gte &gte);
  };

  // `corners` placed in view space through the GTE's rotation and translation (RTPS per corner).
  static ClipPolygon place(psx::cpu::Gte &gte, std::span<const ModelPoint> corners);
  // `points` placed in view space through `pose` in double, past RTPS's 16-bit range.
  static void placeExact(const Pose &pose, std::span<ClipPoint> points);
  // Where `projection` puts `point` on screen, unrounded.
  struct Screen {
    double x;
    double y;
  };
  static Screen screen(const Projection &projection, const ClipPoint &point);
  // Whether all of `points` lie outside one bound of what `visible` keeps, so it keeps nothing of a polygon among them.
  static bool outside(const Projection &projection, std::span<const ClipPoint> points, Columns columns);
  // The nearest depth a cut keeps, as a share of H: the GTE's own limit, and that of host packets, whose places are
  // floats.
  static constexpr double kGteNearest = 1.0 / 2.0;
  static constexpr double kHostNearest = 1.0 / 32.0;
  // What of `polygon` lies past H * `nearest` and inside `columns` and the guest's rows.
  static ClipPolygon
  visible(const Projection &projection, const ClipPolygon &polygon, Columns columns, double nearest = kGteNearest);
};

} // namespace tomba::render
