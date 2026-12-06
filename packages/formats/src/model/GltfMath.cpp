#include "GltfMath.hpp"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace dwe::formats::model::gltf {

Quat multiply(const Quat& a, const Quat& b) {
  return {(a[3] * b[0]) + (a[0] * b[3]) + (a[1] * b[2]) - (a[2] * b[1]),
          (a[3] * b[1]) - (a[0] * b[2]) + (a[1] * b[3]) + (a[2] * b[0]),
          (a[3] * b[2]) + (a[0] * b[1]) - (a[1] * b[0]) + (a[2] * b[3]),
          (a[3] * b[3]) - (a[0] * b[0]) - (a[1] * b[1]) - (a[2] * b[2])};
}

Vec3 cross(const Vec3& a, const Vec3& b) {
  return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]),
          (a[0] * b[1]) - (a[1] * b[0])};
}

Vec3 rotate(const Quat& q, const Vec3& v) {
  const Vec3 axis{q[0], q[1], q[2]};
  const Vec3 c = cross(axis, v);
  const Vec3 t{2.0 * c[0], 2.0 * c[1], 2.0 * c[2]};
  const Vec3 u = cross(axis, t);
  return {v[0] + (q[3] * t[0]) + u[0], v[1] + (q[3] * t[1]) + u[1], v[2] + (q[3] * t[2]) + u[2]};
}

Vec3 normalized(const Vec3& v, const Vec3& fallback) {
  const double length = std::sqrt((v[0] * v[0]) + (v[1] * v[1]) + (v[2] * v[2]));
  if (length == 0.0) {
    return fallback;
  }
  return {v[0] / length, v[1] / length, v[2] / length};
}

Quat toGltfRotation(const std::array<std::int16_t, 3>& angles) {
  const auto about = [&](std::size_t axis) {
    const double half = static_cast<double>(angles[axis]) * std::numbers::pi / Fixed12;
    Quat q{0.0, 0.0, 0.0, std::cos(half)};
    q[axis] = std::sin(half);
    return q;
  };
  const Quat q = multiply(multiply(about(0), about(1)), about(2));
  return {q[0], -q[1], -q[2], q[3]};
}

Vec3 toGltfScale(const std::array<std::int32_t, 3>& scale) {
  return {scale[0] / Fixed12, scale[1] / Fixed12, scale[2] / Fixed12};
}

Vec3 Rigid::apply(const Vec3& v) const {
  const Vec3 r = rotate(rotation, v);
  return {r[0] + translation[0], r[1] + translation[1], r[2] + translation[2]};
}

Rigid Rigid::then(const Rigid& local) const {
  return {.rotation = multiply(rotation, local.rotation), .translation = apply(local.translation)};
}

std::array<float, 16> Rigid::inverseMatrix() const {
  const Quat inverse{-rotation[0], -rotation[1], -rotation[2], rotation[3]};
  const Vec3 x = rotate(inverse, {1.0, 0.0, 0.0});
  const Vec3 y = rotate(inverse, {0.0, 1.0, 0.0});
  const Vec3 z = rotate(inverse, {0.0, 0.0, 1.0});
  const Vec3 t = rotate(inverse, translation);
  const auto f = [](double value) { return static_cast<float>(value); };
  return {f(x[0]), f(x[1]), f(x[2]), 0.0F, f(y[0]),  f(y[1]),  f(y[2]),  0.0F,
          f(z[0]), f(z[1]), f(z[2]), 0.0F, f(-t[0]), f(-t[1]), f(-t[2]), 1.0F};
}

} // namespace dwe::formats::model::gltf
