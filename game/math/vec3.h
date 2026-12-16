// game/math/vec3.h — Vec3: the host-side double vector the solid-object models build their geometry with.
#pragma once

#include <array>
#include <cmath>

namespace tomba::math {

using Vec3 = std::array<double, 3>;

inline Vec3 add(const Vec3 &a, const Vec3 &b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
inline Vec3 subtract(const Vec3 &a, const Vec3 &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
inline Vec3 scale(const Vec3 &a, double s) {
  return {a[0] * s, a[1] * s, a[2] * s};
}
inline Vec3 lerp(const Vec3 &a, const Vec3 &b, double t) {
  return add(a, scale(subtract(b, a), t));
}
inline double dot(const Vec3 &a, const Vec3 &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline Vec3 cross(const Vec3 &a, const Vec3 &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline double length(const Vec3 &a) {
  return std::sqrt(dot(a, a));
}
inline Vec3 normalised(const Vec3 &a) {
  return scale(a, 1.0 / length(a));
}

} // namespace tomba::math
