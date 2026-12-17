#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

#include "mechanics/effects/EffectNumbers.hpp"
#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"
#include "mechanics/movement/Facings.hpp"

// The sub-ops that compute with vectors and numbers; the arguments come in push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

using Combine = std::int32_t (*)(std::int32_t, std::int32_t);
struct PairOp {
  std::string_view name;
  Combine combine;
};

std::int32_t product(std::int32_t a, std::int32_t b) {
  return static_cast<std::int32_t>(static_cast<std::int64_t>(a) * b);
}

std::int32_t quotientOrSelf(std::int32_t a, std::int32_t b) {
  return b == 0 ? a : a / b;
}

std::int32_t masked(std::int32_t a, std::int32_t b) {
  return a & b;
}

// BTL_addVectors ... BTL_shiftVectorsRight: a = a <op> b; a division by 0 leaves a.
constexpr std::array<PairOp, 6> PairOps{{
    {"add_vectors", [](std::int32_t a, std::int32_t b) { return a + b; }},
    {"subtract_vectors", [](std::int32_t a, std::int32_t b) { return a - b; }},
    {"multiply_vectors", product},
    {"divide_vectors", quotientOrSelf},
    {"mask_vectors", masked},
    {"shift_vectors_right",
     [](std::int32_t a, std::int32_t b) { return a >> (static_cast<std::uint32_t>(b) & 31U); }},
}};
// BTL_multiplyVectorByScalar, BTL_divideVectorByScalar, BTL_maskVectorByScalar.
constexpr std::array<PairOp, 3> ScalarOps{{
    {"multiply_vector", product},
    {"divide_vector", quotientOrSelf},
    {"mask_vector", masked},
}};

EffectVector combined(Combine combine, const EffectVector& a, const EffectVector& b) {
  return EffectVector{.x = combine(a.x, b.x), .y = combine(a.y, b.y), .z = combine(a.z, b.z)};
}

// The element-wise sub-ops: vector with vector, or vector with a number on each axis.
bool pairOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  EffectSlot& slot = op.slot;
  if (const auto pair = std::ranges::find(PairOps, name, &PairOp::name); pair != PairOps.end()) {
    slot.setVector(args[0],
                   combined(pair->combine, slot.vectorAt(args[0]), slot.vectorAt(args[1])));
    return true;
  }
  if (const auto scalar = std::ranges::find(ScalarOps, name, &PairOp::name);
      scalar != ScalarOps.end()) {
    slot.setVector(args[0], combined(scalar->combine, slot.vectorAt(args[0]),
                                     {.x = args[1], .y = args[1], .z = args[1]}));
    return true;
  }
  return false;
}

// efe.c: EFERotateVector: the vector turned by RotMatrixZYX, both as 16-bit vectors.
void rotateZyx(const EffectOp& op, const EffectArgs& args) {
  const EffectVector turn = fx::toShort(op.slot.vectorAt(args[0]));
  op.slot.setVector(
      args[1], fx::toShort(fx::apply(fx::rotZYX(turn), fx::toShort(op.slot.vectorAt(args[1])))));
}

// BTL_rotateVectorByAngles: RotMatrixYXZ on the 32-bit vector (ApplyMatrixLV).
void rotateYxz(const EffectOp& op, const EffectArgs& args) {
  const EffectVector turn = fx::toShort(op.slot.vectorAt(args[0]));
  op.slot.setVector(args[1], fx::apply(fx::rotYXZ(turn), op.slot.vectorAt(args[1])));
}

void combineRotations(const EffectOp& op, const EffectArgs& args) {
  op.slot.setVector(args[0],
                    fx::toShort(fx::combineRotations(fx::toShort(op.slot.vectorAt(args[0])),
                                                     fx::toShort(op.slot.vectorAt(args[1])))));
}

// BTL_normalizeRotationAngles(2): YXZ angles as RotMatrix's (matrixToEuler1) or YXZ ones again
// (matrixToEuler2).
void normalizeRotation(const EffectOp& op, const EffectArgs& args, bool asRotMatrix) {
  const EffectMatrix m = fx::rotYXZ(fx::toShort(op.slot.vectorAt(args[1])));
  op.slot.setVector(args[0], fx::toShort(asRotMatrix ? fx::eulerXYZ(m) : fx::eulerYXZ(m)));
}

// BTL_calculateSine, BTL_calculateCosine: scale * rsin(angle) / 4096.
void trigonometry(const EffectOp& op, const EffectArgs& args, bool sine) {
  const std::int32_t angle = args[0] & AngleMask;
  const std::int32_t trig = sine ? fx::rsin(angle) : fx::rcos(angle);
  op.slot.write(args[2], EffectWidth::Int32, (args[1] * trig) >> FixedShift);
}

// BTL_interpolateValue: from start to end as t goes from t0 to t1, clamped.
void interpolateValue(const EffectOp& op, const EffectArgs& args) {
  std::int32_t low = args[1];
  std::int32_t high = args[2];
  if (high < low) {
    std::swap(low, high);
  }
  const std::int32_t t = std::clamp(args[3], low, high);
  const std::int32_t start = args[4];
  const std::int32_t end = args[5];
  op.slot.write(args[0], EffectWidth::Int32,
                low == high ? start
                            : start + static_cast<std::int32_t>(static_cast<std::int64_t>(t - low) *
                                                                (end - start) / (high - low)));
}

// BTL_interpolateVector: lerp on each axis.
void interpolateVector(const EffectOp& op, const EffectArgs& args) {
  const EffectVector from = op.slot.vectorAt(args[0]);
  const EffectVector to = op.slot.vectorAt(args[1]);
  const auto at = [&](std::int32_t a, std::int32_t b) {
    return fx::lerp(a, b, args[2], args[3], args[4]);
  };
  op.slot.setVector(args[5], {.x = at(from.x, to.x), .y = at(from.y, to.y), .z = at(from.z, to.z)});
}

constexpr auto VectorOps = std::to_array<EffectOpEntry>({
    {.name = "copy_vector",
     .run = [](const EffectOp& op,
               const EffectArgs& args) { op.slot.setVector(args[0], op.slot.vectorAt(args[1])); }},
    {.name = "rotate_vector_zyx", .run = rotateZyx},
    {.name = "rotate_vector_yxz", .run = rotateYxz},
    {.name = "combine_rotations", .run = combineRotations},
    {.name = "normalize_rotation",
     .run = [](const EffectOp& op, const EffectArgs& args) { normalizeRotation(op, args, true); }},
    {.name = "normalize_rotation_2",
     .run = [](const EffectOp& op, const EffectArgs& args) { normalizeRotation(op, args, false); }},
    {.name = "get_euler_angles",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           op.slot.setVector(args[0], fx::toShort(fx::toEulerAngles(op.slot.vectorAt(args[1]))));
         }},
    {.name = "vector_length",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           op.slot.write(args[0], EffectWidth::Int32, fx::distance(op.slot.vectorAt(args[1])));
         }},
    {.name = "sine",
     .run = [](const EffectOp& op, const EffectArgs& args) { trigonometry(op, args, true); }},
    {.name = "cosine",
     .run = [](const EffectOp& op, const EffectArgs& args) { trigonometry(op, args, false); }},
    {.name = "interpolate_value", .run = interpolateValue},
    {.name = "interpolate_vector", .run = interpolateVector},
});

} // namespace

bool vectorOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return pairOp(op, name, args) || runEffectOp(VectorOps, op, name, args);
}

} // namespace dwe::game::battle
