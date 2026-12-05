#include "show/ShowMath.hpp"

#include <CoreOriginalMath.hpp>

#include <cmath>

namespace dwe::game::tournament::show {

namespace {

using core::original::rcos;
using core::original::rsin;

// RotMatrixZYX(pitch, yaw, 0) applied to (0, 0, distance) (ApplyMatrixLV).
ShowPoint turned(std::int32_t pitch, std::int32_t yaw, std::int32_t distance) {
  const std::int64_t sx = rsin(pitch);
  const std::int64_t cx = rcos(pitch);
  const std::int64_t sy = rsin(yaw);
  const std::int64_t cy = rcos(yaw);
  const std::int64_t m02 = (sy * cx) / One;
  const std::int64_t m12 = -sx;
  const std::int64_t m22 = (cy * cx) / One;
  return {static_cast<std::int32_t>((m02 * distance) / One),
          static_cast<std::int32_t>((m12 * distance) / One),
          static_cast<std::int32_t>((m22 * distance) / One)};
}

ShowPoint plus(ShowPoint a, ShowPoint b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

} // namespace

std::int32_t groundDistance(std::int64_t dx, std::int64_t dz) {
  auto root = static_cast<std::int64_t>(std::sqrt(static_cast<double>((dx * dx) + (dz * dz))));
  while (root * root > (dx * dx) + (dz * dz)) {
    --root;
  }
  while ((root + 1) * (root + 1) <= (dx * dx) + (dz * dz)) {
    ++root;
  }
  return static_cast<std::int32_t>(root);
}

ShowBones defaultBones(ArenaPoint at, ShowBody body) {
  return {.root = {at.x, -body.height / 2, at.z}, .node1Y = -body.height / 2};
}

ShowView viewFromBone(const ShowBones& bones, std::int32_t pitch, std::int32_t yaw,
                      std::int32_t distance) {
  ShowView view;
  view.target = {bones.root[0], bones.node1Y, bones.root[2]};
  view.eye = plus(view.target, turned(pitch, yaw, distance));
  view.projection = 0x15e;
  return view;
}

} // namespace dwe::game::tournament::show
