#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <vector>

#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"

// The hit checks under the flight probe (EffectRunner::touchBodies), which test the effects'
// instances against the fighters' bodies, and find_hit_entity, which always does; the arguments
// come in push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

constexpr std::int32_t Quarter512 = 0x80;
constexpr std::int32_t AngleMask = 0xFFF;
constexpr std::int32_t QuarterTurn = 0x400;
constexpr std::int32_t HalfTurn = 0x800;
constexpr std::int32_t FixedShift = 12;
constexpr std::int32_t PairBytes = 8;

// The processor's multiply, which keeps the low 32 bits of the product.
std::int32_t wrappingProduct(std::int32_t a, std::int32_t b) {
  return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b));
}

// A point's place around a rectangle: 3, 4 or 5 left of it, across it or right of it, 3 less below
// it and 3 more above it (4 is inside).
std::int32_t regionOf(std::int16_t x, std::int16_t z, const std::array<std::int16_t, 4>& rect) {
  std::int32_t code = 4;
  if (rect[2] < x) {
    code = 5;
  } else if (x < rect[0]) {
    code = 3;
  }
  if (rect[3] < z) {
    code += 3;
  } else if (z < rect[1]) {
    code -= 3;
  }
  return code;
}

// effect_common.c: doSomethingWithSomePoints: whether the line from (x0, z0) to (x1, z1) touches
// the rectangle of half-side `half` around (cx, cz), everything cut to 16 bits as the console's
// short vectors keep it (the rectangle min x, min z, max x, max z). An end inside it touches; ends
// on opposite sides (left and right, below and above, or opposite corners, even when the line
// passes the corner by) touch; ends in one row or one column of the regions around it do not;
// otherwise it touches when the rectangle's corners are not all on one side of the line, from the
// cross products in 32 bits as the processor makes them (a product past 32 bits wraps, and a line
// through the first corner never touches).
bool lineTouchesRect(std::int32_t x0, std::int32_t z0, std::int32_t x1, std::int32_t z1,
                     std::int32_t cx, std::int32_t cz, std::int32_t half) {
  const auto cut = [](std::int32_t value) { return static_cast<std::int16_t>(value); };
  const std::array<std::int16_t, 4> rect = {cut(cx - half), cut(cz - half), cut(cx + half),
                                            cut(cz + half)};
  const std::array<std::array<std::int16_t, 2>, 2> line = {
      {{cut(x0), cut(z0)}, {cut(x1), cut(z1)}}};
  std::array<std::int32_t, 2> code{};
  for (std::size_t i = 0; i < line.size(); ++i) {
    code.at(i) = regionOf(line.at(i)[0], line.at(i)[1], rect);
    if (code.at(i) == 4) {
      return true;
    }
  }
  constexpr std::int32_t Opposite = 8;
  constexpr std::int32_t RowSize = 3;
  if (code[0] + code[1] == Opposite) {
    return true;
  }
  if (code[0] / RowSize == code[1] / RowSize || code[0] % RowSize == code[1] % RowSize) {
    return false;
  }
  const std::int32_t dx = line[1][0] - line[0][0];
  const std::int32_t dz = line[1][1] - line[0][1];
  const auto side = [&](std::int16_t x, std::int16_t z) {
    const std::int32_t cornerX = x - line[0][0];
    const std::int32_t cornerZ = z - line[0][1];
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(wrappingProduct(dx, cornerZ)) -
                                     static_cast<std::uint32_t>(wrappingProduct(dz, cornerX)));
  };
  const std::int32_t first = side(rect[0], rect[1]);
  const std::array<std::int32_t, 3> others = {side(rect[2], rect[1]), side(rect[0], rect[3]),
                                              side(rect[2], rect[3])};
  return std::ranges::any_of(
      others, [first](std::int32_t other) { return wrappingProduct(first, other) < 0; });
}

// battle_effect.c: BTL_calculateAttackHitPosition: the point `radius` from the fighter's root
// toward `other`, at its height.
EffectVector bodyPointToward(const EffectBody& body, const EffectVector& other) {
  const double dx = static_cast<double>(other.x) - body.location.x;
  const double dz = static_cast<double>(other.z) - body.location.z;
  const double length = std::hypot(dx, dz);
  if (length == 0.0) {
    return body.location;
  }
  return {.x = body.location.x + static_cast<std::int32_t>(std::lround(dx * body.radius / length)),
          .y = body.location.y - body.height,
          .z = body.location.z + static_cast<std::int32_t>(std::lround(dz * body.radius / length))};
}

// aabb.c: findAABBHitEntity: the fighter's box is radius / 2 wide and its height tall, from the
// ground up, grown by `extent` round the point.
bool inBox(const EffectVector& at, const EffectBody& body, const EffectVector& extent) {
  const std::int64_t dx = static_cast<std::int64_t>(at.x) - body.location.x;
  const std::int64_t dy = static_cast<std::int64_t>(at.y) - (body.location.y - (body.height >> 1));
  const std::int64_t dz = static_cast<std::int64_t>(at.z) - body.location.z;
  return std::abs(dx) <= extent.x + (body.radius >> 1) &&
         std::abs(dy) <= extent.y + (body.height >> 1) &&
         std::abs(dz) <= extent.z + (body.radius >> 1);
}

// BTL_findHitEntity(found, mode, extent): 1 when the box at the instance touches a standing fighter
// but the source, one not hit yet in mode 0 (isHit), any in mode 1; it marks nothing (the
// check_collision after it does).
void findHitEntity(const EffectOp& op, const EffectArgs& args) {
  const EffectVector at = op.instancePosition();
  const EffectVector extent = op.slot.vectorAt(args[2]);
  const std::optional<FighterId> source = op.self().source;
  const bool any = std::ranges::any_of(op.engine.fighters.all(), [&](FighterId fighter) {
    const std::optional<EffectBody> body = op.engine.fighters.body(fighter);
    return fighter != source && body && body->standing && inBox(at, *body, extent) &&
           (args[1] != 0 || !std::ranges::contains(op.slot.hitTargets, fighter));
  });
  op.slot.write(args[0], EffectWidth::Int32, any ? 1 : 0);
}

// BTL_checkTargetCollision(offset, angle, hit, radius): within `radius` of the target's root on the
// ground; it marks nothing. A touch also leaves the angle around the target and the point `radius`
// from its root on that side, which Meteor Wing adds to the target's bone to place its hit.
void checkTargetCollision(const EffectOp& op, const EffectArgs& args) {
  const EffectVector at = op.instancePosition();
  const std::optional<EffectMatrix> root = op.engine.fighters.node(op.self().target, 0);
  const std::int64_t dx = root ? at.x - root->t.x : 0;
  const std::int64_t dz = root ? at.z - root->t.z : 0;
  const std::int32_t r = args[3];
  const bool near = root && (dx * dx) + (dz * dz) <= static_cast<std::int64_t>(r) * r;
  op.slot.write(args[2], EffectWidth::Int32, near ? 1 : 0);
  if (!near) {
    return;
  }
  const std::int32_t angle =
      ((-(fx::atan4096(static_cast<std::int32_t>(dx), static_cast<std::int32_t>(dz)) -
          QuarterTurn)) &
       AngleMask) +
      HalfTurn;
  op.slot.write(args[1], EffectWidth::Int32, angle);
  // The angle again, 512 a turn.
  const std::int32_t turn = Quarter512 - (angle >> 3);
  op.slot.write(args[0], EffectWidth::Int32, (r * fx::cos512(turn)) >> FixedShift);
  op.slot.write(args[0] + PairBytes, EffectWidth::Int32, (r * fx::sin512(turn)) >> FixedShift);
}

// The three checks that mark the fighters they hit.
enum class HitShape : std::uint8_t { Box, Radius, Line };

// Whether a check of the shape at `at` hits the fighter's body.
bool hits(HitShape shape, const EffectVector& at, const EffectBody& body, const EffectArgs& args,
          const EffectVector& extent, const std::optional<EffectBody>& source) {
  const std::int64_t dx = static_cast<std::int64_t>(at.x) - body.location.x;
  const std::int64_t dz = static_cast<std::int64_t>(at.z) - body.location.z;
  switch (shape) {
  case HitShape::Box:
    return inBox(at, body, extent);
  case HitShape::Radius: {
    // BTL_applyRadiusAttackHit: the squares of the radii added, not the radii.
    const std::int64_t r = args[0];
    return (dx * dx) + (dz * dz) <=
           (r * r) + (static_cast<std::int64_t>(body.radius) * body.radius);
  }
  case HitShape::Line:
    // BTL_applyLineAttackHit: the line from the instance to the source crosses the fighter's
    // square.
    return source && lineTouchesRect(at.x, at.z, source->location.x, source->location.z,
                                     body.location.x, body.location.z, body.radius);
  }
  return false;
}

// check_collision and BTL_applyBoxAttackHit, BTL_applyRadiusAttackHit, BTL_applyLineAttackHit:
// every standing fighter but the source and those hit already that the check touches is marked
// and kept as a touch.
void applyHit(const EffectOp& op, const EffectArgs& args, HitShape shape) {
  const EffectVector at = op.instancePosition();
  const EffectSubEffect& self = op.self();
  const EffectVector extent = shape == HitShape::Box ? op.slot.vectorAt(args[0]) : EffectVector{};
  const std::optional<EffectBody> source = op.engine.fighters.body(self.source);
  bool any = false;
  for (const FighterId fighter : op.engine.fighters.all()) {
    if (fighter == self.source || std::ranges::contains(op.slot.hitTargets, fighter)) {
      continue;
    }
    const std::optional<EffectBody> body = op.engine.fighters.body(fighter);
    if (!body || !body->standing || !hits(shape, at, *body, args, extent, source)) {
      continue;
    }
    op.slot.hitTargets.push_back(fighter);
    // The box check registers the hit at the instance; the radius and line checks on the
    // fighter's body, its radius toward the source (BTL_calculateAttackHitPosition).
    const bool onBody = shape != HitShape::Box && source.has_value();
    op.engine.probe.touched.push_back({.fighter = fighter,
                                       .at = onBody ? bodyPointToward(*body, source->location) : at,
                                       .onBody = onBody,
                                       .committed = self.detached});
    any = true;
    // BTL_applyBoxAttackHit stops at the first fighter it hits.
    if (shape == HitShape::Box) {
      break;
    }
  }
  op.slot.write(args[1], EffectWidth::Int32, any ? 1 : 0);
}

constexpr auto TouchOps = std::to_array<EffectOpEntry>({
    {.name = "find_hit_entity", .run = findHitEntity, .minArgs = 3},
    {.name = "check_target_collision", .run = checkTargetCollision, .minArgs = 4},
    {.name = "check_collision",
     .run = [](const EffectOp& op, const EffectArgs& args) { applyHit(op, args, HitShape::Box); },
     .minArgs = 2},
    {.name = "apply_box_hit",
     .run = [](const EffectOp& op, const EffectArgs& args) { applyHit(op, args, HitShape::Box); },
     .minArgs = 2},
    {.name = "apply_radius_hit",
     .run = [](const EffectOp& op,
               const EffectArgs& args) { applyHit(op, args, HitShape::Radius); },
     .minArgs = 2},
    {.name = "apply_line_hit",
     .run = [](const EffectOp& op, const EffectArgs& args) { applyHit(op, args, HitShape::Line); },
     .minArgs = 2},
});

} // namespace

bool touchOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return runEffectOp(TouchOps, op, name, args);
}

} // namespace dwe::game::battle
