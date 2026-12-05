#pragma once

#include <array>
#include <cstdint>

namespace dwe::formats::model::gltf {

using Vec3 = std::array<double, 3>;
using Quat = std::array<double, 4>; // x, y, z, w, as glTF stores it

inline constexpr double Fixed12 = 4096.0;
inline constexpr Quat IdentityRotation{0.0, 0.0, 0.0, 1.0};

Quat multiply(const Quat& a, const Quat& b);
Vec3 cross(const Vec3& a, const Vec3& b);
Vec3 rotate(const Quat& q, const Vec3& v);

// Returns the vector scaled to length 1, or fallback if it has no length.
Vec3 normalized(const Vec3& v, const Vec3& fallback);

// The console's Y and Z point down and into the screen; glTF's point up and out of it. Turning 180
// degrees about X takes one to the other without changing handedness, so windings and rotations
// keep their meaning.
inline Vec3 toGltf(double x, double y, double z) {
  return {x, -y, -z};
}

template <typename T>
Vec3 toGltf(const std::array<T, 3>& v) {
  return toGltf(static_cast<double>(v[0]), static_cast<double>(v[1]), static_cast<double>(v[2]));
}

// RotMatrix: Rx·Ry·Rz with 4096 = 360 degrees, then turned like the axes.
Quat toGltfRotation(const std::array<std::int16_t, 3>& angles);
Vec3 toGltfScale(const std::array<std::int32_t, 3>& scale);

// A transform without scale: the bind pose, where every vertex is placed.
struct Rigid {
  Quat rotation = IdentityRotation;
  Vec3 translation{};

  [[nodiscard]] Vec3 apply(const Vec3& v) const;
  [[nodiscard]] Rigid then(const Rigid& local) const;
  // The inverse as a column-major 4x4 matrix.
  [[nodiscard]] std::array<float, 16> inverseMatrix() const;
};

} // namespace dwe::formats::model::gltf
