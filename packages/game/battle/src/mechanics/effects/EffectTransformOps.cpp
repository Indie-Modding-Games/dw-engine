#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <utility>

#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"

// The sub-ops that place and turn the running instance (EfeInstance.transform); the arguments come
// in push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

constexpr std::int32_t FullCircle512 = 0x1FF;
constexpr std::int32_t Quarter512 = 0x80;
constexpr std::int32_t AngleMask = 0xFFF;
constexpr std::int32_t QuarterTurn = 0x400;
constexpr std::int32_t HalfTurn = 0x800;
constexpr std::int32_t FullTurn = 0x1000;
constexpr std::int32_t FixedShift = 12;
constexpr std::int32_t VectorBytes = 12;
constexpr std::int32_t Int32Bytes = 4;
constexpr std::int32_t PairBytes = 8;
constexpr std::int32_t Int16Bytes = 2;
// BTL_setTransformToSourceBone moves the point 25 units forward.
constexpr std::int32_t SourceBoneForward = 25;

// The sign-extended angle from -2048 to 2048 the steering sub-ops turn by.
std::int32_t centred(std::int32_t angle) {
  angle &= AngleMask;
  return angle >= HalfTurn + 1 ? angle - FullTurn : angle;
}

// Turns toward `wanted`, at most `limit` either way.
std::int32_t limited(std::int32_t wanted, std::int32_t limit) {
  if (wanted > 0) {
    return wanted < limit ? wanted : limit;
  }
  return -wanted < limit ? wanted : -limit;
}

// The ground direction of an EfeVector after turning it -yaw about y (RotMatrixZYX with only y).
EffectVector intoYaw(const EffectVector& d, std::int32_t yaw) {
  return fx::toShort(
      fx::apply(fx::rotZYX({.x = 0, .y = fx::toShort(-yaw), .z = 0}), fx::toShort(d)));
}

std::int32_t positionOf(const EffectOp& op) {
  return op.instanceAddress(InstancePosition);
}

std::int32_t rotationOf(const EffectOp& op) {
  return op.instanceAddress(InstanceRotation);
}

std::int32_t rotationY(const EffectOp& op, std::optional<FighterId> fighter) {
  const std::optional<EffectBody> body = op.engine.fighters.body(fighter);
  return body ? body->rotationY : 0;
}

// BTL_setTransformToBoneOffset, BTL_setTransformToBoneMatrix: the source's bone of the bone-offset
// entry, with the entry's offset in the bone's space.
std::pair<EffectVector, EffectMatrix> boneOffsetPoint(const EffectOp& op) {
  const EffectSubEffect& self = op.self();
  const assets::EffectBoneOffset entry = self.boneOffset.value_or(assets::EffectBoneOffset{});
  const EffectMatrix m = op.engine.fighters.node(self.source, entry.bone).value_or(EffectMatrix{});
  EffectVector at =
      fx::toShort(fx::apply(m, {.x = entry.offset[0], .y = entry.offset[1], .z = entry.offset[2]}));
  at = {.x = at.x + m.t.x, .y = at.y + m.t.y, .z = at.z + m.t.z};
  return {at, m};
}

// BTL_setTransformToSourceBone, BTL_setTransformToTargetBone: a node's point, moved `forward`
// along the fighter's facing, facing as the fighter does.
void nodeForward(const EffectOp& op, std::optional<FighterId> fighter, std::int32_t node,
                 std::int32_t forward) {
  const EffectVector t = op.engine.fighters.node(fighter, node).value_or(EffectMatrix{}).t;
  const std::int32_t yaw = rotationY(op, fighter);
  const std::int32_t s1 = fx::sin512(-(yaw >> 3));
  const std::int32_t s2 = fx::sin512(-(((yaw >> 3) + Quarter512) & FullCircle512));
  op.slot.setVector(positionOf(op), {.x = t.x + ((forward * s1) >> FixedShift),
                                     .y = t.y,
                                     .z = t.z + ((forward * s2) >> FixedShift)});
  op.slot.setVector(rotationOf(op), {.x = 0, .y = yaw, .z = 0});
}

void toBoneOffset(const EffectOp& op) {
  op.slot.setVector(positionOf(op), boneOffsetPoint(op).first);
  op.slot.setVector(rotationOf(op), {.x = 0, .y = rotationY(op, op.self().source), .z = 0});
}

// battle_effect.c: BTL_initializeEFETransform: the parent's transform, or the bone offset's.
void initTransform(const EffectOp& op, const EffectArgs& /*args*/) {
  const std::optional<std::uint32_t> previous = op.registers().previous;
  if (!previous) {
    toBoneOffset(op);
    return;
  }
  const auto parent = static_cast<std::int32_t>(*previous);
  op.slot.setVector(positionOf(op), op.slot.vectorAt(parent + InstancePosition));
  op.slot.setVector(rotationOf(op), op.slot.vectorAt(parent + InstanceRotation));
}

void toBoneMatrix(const EffectOp& op, const EffectArgs& /*args*/) {
  const auto [at, m] = boneOffsetPoint(op);
  op.slot.setVector(positionOf(op), at);
  op.slot.setVector(rotationOf(op), fx::toShort(fx::eulerYXZ(m)));
}

// BTL_copyFromParentTransform, BTL_copyToParentTransform: bytes between the instance's data and
// its parent's (the first sizes only the latter knows).
void copyWithParent(const EffectOp& op, const EffectArgs& args, bool fromParent) {
  const std::optional<std::uint32_t> previous = op.registers().previous;
  if (!previous) {
    return;
  }
  const std::int32_t parent = static_cast<std::int32_t>(*previous) + args[1];
  const std::int32_t source = fromParent ? parent : args[0];
  const std::int32_t destination = fromParent ? args[0] : parent;
  const std::int32_t size = args[2];
  if (size == VectorBytes || size == Int32Bytes || (size == PairBytes && !fromParent)) {
    for (std::int32_t at = 0; at < size; at += Int32Bytes) {
      op.slot.write(destination + at, EffectWidth::Int32,
                    op.slot.read(source + at, EffectWidth::Int32));
    }
  } else if (size == Int16Bytes || size == 1) {
    const auto width = size == 1 ? EffectWidth::Int8 : EffectWidth::Int16;
    op.slot.write(destination, width, op.slot.read(source, width));
  }
}

// BTL_rotateTransformTowardPoint.
void facePoint(const EffectOp& op, const EffectArgs& args) {
  const EffectVector target = op.slot.vectorAt(args[0]);
  const EffectVector at = op.slot.vectorAt(positionOf(op));
  const std::int32_t angle = fx::atan4096(target.x - at.x, target.z - at.z) - QuarterTurn;
  op.slot.write(rotationOf(op) + Int32Bytes, EffectWidth::Int32, (-angle) & AngleMask);
}

// BTL_steerTransformTowardPoint: turn at most max_turn toward the point on the ground, then move
// speed units along the facing.
void steerTowardPoint(const EffectOp& op, const EffectArgs& args) {
  const EffectVector target = op.slot.vectorAt(args[0]);
  EffectVector at = op.slot.vectorAt(positionOf(op));
  EffectVector turn = op.slot.vectorAt(rotationOf(op));
  const EffectVector local = intoYaw({.x = target.x - at.x, .y = 0, .z = target.z - at.z}, turn.y);
  const std::int32_t wanted = centred(-(fx::atan4096(local.x, local.z) - QuarterTurn));
  turn.y += limited(wanted, args[2]);
  op.slot.write(rotationOf(op) + Int32Bytes, EffectWidth::Int32, turn.y);
  const EffectVector step = fx::toShort(
      fx::apply(fx::rotZYX(fx::toShort(turn)), {.x = 0, .y = 0, .z = fx::toShort(-args[1] * 8)}));
  at = {.x = at.x + (step.x >> 3), .y = at.y + (step.y >> 3), .z = at.z + (step.z >> 3)};
  op.slot.setVector(positionOf(op), at);
}

// The homing speed: up while on course (130%), down while turning (82%).
std::int32_t homingSpeed(std::int32_t speed, std::int32_t turned, std::int32_t limit,
                         std::int32_t minSpeed, std::int32_t maxSpeed) {
  constexpr std::int32_t OnCourse = 40;
  constexpr std::int32_t SpeedUp = 130;
  constexpr std::int32_t SlowDown = 82;
  constexpr std::int32_t Percent = 100;
  if (limit * OnCourse / Percent >= turned) {
    return std::min(speed * SpeedUp / Percent, maxSpeed);
  }
  return std::max(speed * SlowDown / Percent, minSpeed);
}

// battle_effect.c: BTL_applyHomingMovement: turn the yaw and the pitch toward the point at most
// max_turn each, speed up while on course and slow down while turning, then move.
void homeTowardPoint(const EffectOp& op, const EffectArgs& args) {
  EffectSlot& slot = op.slot;
  const EffectVector target = slot.vectorAt(args[0]);
  const std::int32_t speedAt = args[4];
  const std::int32_t limit = args[5];
  const EffectVector at = slot.vectorAt(positionOf(op));
  EffectVector turn = slot.vectorAt(rotationOf(op));
  const EffectVector local =
      intoYaw({.x = target.x - at.x, .y = target.y - at.y, .z = target.z - at.z}, turn.y);
  const std::int32_t yaw = limited(centred(-(fx::atan4096(local.x, local.z) - QuarterTurn)), limit);
  turn.y += yaw;
  const std::int32_t pitch =
      limited(centred(fx::atan4096(local.y, local.z) - QuarterTurn - turn.z), limit);
  turn.z += pitch;
  if (const std::int32_t wrapped = turn.z & AngleMask; wrapped >= QuarterTurn && wrapped < 0xC00) {
    turn.z = HalfTurn - turn.z;
  }
  slot.write(rotationOf(op) + Int32Bytes, EffectWidth::Int32, turn.y);
  slot.write(rotationOf(op) + PairBytes, EffectWidth::Int32, turn.z);
  const std::int32_t speed = homingSpeed(slot.read(speedAt, EffectWidth::Int32),
                                         std::abs(pitch) + std::abs(yaw), limit, args[1], args[2]);
  slot.write(speedAt, EffectWidth::Int32, speed);
  EffectVector step = fx::toShort(fx::apply(fx::rotZYX({.x = fx::toShort(turn.z), .y = 0, .z = 0}),
                                            {.x = 0, .y = 0, .z = fx::toShort(-speed << 3)}));
  step = fx::toShort(fx::apply(fx::rotZYX({.x = 0, .y = fx::toShort(turn.y), .z = 0}), step));
  slot.setVector(positionOf(op),
                 {.x = at.x + (step.x >> 3), .y = at.y + (step.y >> 3), .z = at.z + (step.z >> 3)});
}

// BTL_getScatteredSpawnPosition: the bone of the bone offset (without a parent) or the parent's
// position, scattered by up to half the range either way.
void scatteredSpawnPosition(const EffectOp& op, const EffectArgs& args) {
  const EffectSubEffect& self = op.self();
  EffectVector out;
  if (const std::optional<std::uint32_t> previous = op.registers().previous) {
    out = op.slot.vectorAt(static_cast<std::int32_t>(*previous) + InstancePosition);
  } else {
    const std::int16_t bone = self.boneOffset ? self.boneOffset->bone : std::int16_t{0};
    out = op.engine.fighters.node(self.source, bone).value_or(EffectMatrix{}).t;
  }
  if (const std::int32_t range = args[1]; range > 0) {
    const auto scatter = [&] {
      return static_cast<std::int32_t>(op.engine.rolls.draw() % static_cast<std::uint32_t>(range)) -
             (range >> 1);
    };
    out.x += scatter();
    out.y += scatter();
    out.z += scatter();
  }
  op.slot.setVector(args[0], out);
}

// BTL_centerTransformOnEntities: the mean of the other fighters' points.
void centerOnEntities(const EffectOp& op, const EffectArgs& /*args*/) {
  EffectVector sum;
  std::int32_t count = 0;
  for (const FighterId fighter : op.engine.fighters.all()) {
    if (op.self().source == fighter) {
      continue;
    }
    if (const std::optional<EffectMatrix> m = op.engine.fighters.drawnNode(fighter, 0)) {
      sum = {.x = sum.x + m->t.x, .y = sum.y + m->t.y, .z = sum.z + m->t.z};
      ++count;
    }
  }
  if (count > 0) {
    sum = {.x = sum.x / count, .y = sum.y / count, .z = sum.z / count};
  }
  op.slot.setVector(positionOf(op), sum);
  op.slot.setVector(rotationOf(op), {});
}

// BTL_calculatePolarOffset: x and z of a point at a radius and angle (512 per turn).
void polarOffset(const EffectOp& op, const EffectArgs& args) {
  const std::int32_t angle = args[1];
  const std::int32_t radius = args[2];
  op.slot.write(args[0] + PairBytes, EffectWidth::Int32,
                (radius * fx::sin512(Quarter512 - angle)) >> FixedShift);
  op.slot.write(args[0], EffectWidth::Int32,
                (radius * fx::cos512(Quarter512 - angle)) >> FixedShift);
}

constexpr auto TransformOps = std::to_array<EffectOpEntry>({
    {.name = "init_transform", .run = initTransform},
    {.name = "set_transform_to_bone_offset",
     .run = [](const EffectOp& op, const EffectArgs& /*args*/) { toBoneOffset(op); }},
    {.name = "set_transform_to_bone_matrix", .run = toBoneMatrix},
    {.name = "set_transform_to_source_bone",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           nodeForward(op, op.self().source, args[0], SourceBoneForward);
         }},
    {.name = "set_transform_to_target_bone",
     .run = [](const EffectOp& op,
               const EffectArgs& args) { nodeForward(op, op.self().target, args[0], args[1]); }},
    {.name = "copy_from_parent",
     .run = [](const EffectOp& op, const EffectArgs& args) { copyWithParent(op, args, true); }},
    {.name = "copy_to_parent",
     .run = [](const EffectOp& op, const EffectArgs& args) { copyWithParent(op, args, false); }},
    {.name = "face_point", .run = facePoint},
    {.name = "steer_toward_point", .run = steerTowardPoint},
    {.name = "home_toward_point", .run = homeTowardPoint},
    {.name = "get_scattered_spawn_position", .run = scatteredSpawnPosition},
    {.name = "center_on_entities", .run = centerOnEntities},
    {.name = "polar_offset", .run = polarOffset},
});

} // namespace

bool transformOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return runEffectOp(TransformOps, op, name, args);
}

} // namespace dwe::game::battle
