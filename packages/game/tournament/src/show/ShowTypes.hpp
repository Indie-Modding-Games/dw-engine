#pragma once

#include <array>
#include <cstdint>

// Points are the original's axes and units (y down), angles 4096 a turn.
namespace dwe::game::tournament {

using ShowPoint = std::array<std::int32_t, 3>;

// GS_VIEWPOINT (the eye vp and the point it looks at vr) and the projection (VIEWPORT_DISTANCE).
struct ShowView {
  ShowPoint eye{};
  ShowPoint target{};
  std::int32_t projection = 0;

  friend bool operator==(const ShowView&, const ShowView&) = default;
};

// A fighter's size (its species' height and radius).
struct ShowBody {
  std::int32_t height = 0;
  std::int32_t radius = 0;
};

// Where a fighter's model nodes are on this frame (calculateBoneMatrix): its node 0 and the height
// of its node 1, which the cameras hang on; the app reads them from the drawn pose. Without them
// the cameras use the fighter's feet and half its height.
struct ShowBones {
  ShowPoint root{};
  std::int32_t node1Y = 0;
};

} // namespace dwe::game::tournament
