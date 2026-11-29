#include <dwe/core/log.hpp>
#include <dwe/session/effect_fixes.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

namespace {

using assets::EffectInstruction;
using assets::EffectOpcode;
using assets::EffectOperator;
using assets::EffectVariable;

constexpr std::uint32_t ThrowStart = 0x0880;
constexpr std::uint32_t ThrowEnd = 0x0904;
constexpr std::uint32_t Landing = 0x0982;
constexpr std::int16_t ThrowTicks = 12;
constexpr std::int16_t ThrowUp = -38;
constexpr std::int16_t Position = 0x04;
constexpr std::int16_t Rotation = 0x10;
constexpr std::int16_t Phase = 0x1C;
constexpr std::int16_t Velocity = 0x24;
constexpr std::int16_t VelocityY = 0x28;
constexpr std::int16_t VelocityZ = 0x2C;

// An instruction as the fix compares it: what it does, not where.
struct Shape {
  EffectOpcode opcode;
  std::int16_t value = 0;
  std::int16_t offset = 0;
  EffectOperator op = EffectOperator::Set;
  std::string_view sub{};
};

bool matches(const EffectInstruction& in, const Shape& shape) {
  switch (shape.opcode) {
  case EffectOpcode::LoadImmediate:
  case EffectOpcode::PushImmediate:
    return in.opcode == shape.opcode && in.value == shape.value;
  case EffectOpcode::ApplyOperator:
    return in.opcode == shape.opcode && !in.variable.base && in.variable.offset == shape.offset &&
           in.op == shape.op;
  case EffectOpcode::PushAddress:
    return in.opcode == shape.opcode && !in.variable.base && in.variable.offset == shape.offset;
  case EffectOpcode::SubOp:
    return in.opcode == shape.opcode && in.sub == shape.sub;
  default:
    return in.opcode == shape.opcode;
  }
}

// The original's throw from ThrowStart: the frame, the bomb's bone transform, the bomb in the hand,
// the spin, the lob (0, 0, 100) turned by the caster's angles and the jump to the routine's end.
constexpr std::array ThrowShapes{
    Shape{.opcode = EffectOpcode::LoadVariable},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = 0},
    Shape{.opcode = EffectOpcode::PushImmediate, .value = 0},
    Shape{.opcode = EffectOpcode::PushAddress, .offset = Position},
    Shape{.opcode = EffectOpcode::PushAddress, .offset = Rotation},
    Shape{.opcode = EffectOpcode::SubOp, .sub = "get_source_bone_transform"},
    Shape{.opcode = EffectOpcode::PushAddress, .offset = Position},
    Shape{.opcode = EffectOpcode::PushImmediate, .value = 4},
    Shape{.opcode = EffectOpcode::PushImmediate, .value = 12},
    Shape{.opcode = EffectOpcode::SubOp, .sub = "copy_from_parent"},
    Shape{.opcode = EffectOpcode::LoadImmediate, .value = 256},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = Rotation},
    Shape{.opcode = EffectOpcode::LoadImmediate, .value = 2048},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = 0x14, .op = EffectOperator::Add},
    Shape{.opcode = EffectOpcode::LoadImmediate, .value = 0},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = Velocity},
    Shape{.opcode = EffectOpcode::LoadImmediate, .value = 0},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = VelocityY},
    Shape{.opcode = EffectOpcode::LoadImmediate, .value = 100},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = VelocityZ},
    Shape{.opcode = EffectOpcode::PushAddress, .offset = Rotation},
    Shape{.opcode = EffectOpcode::PushAddress, .offset = Velocity},
    Shape{.opcode = EffectOpcode::SubOp, .sub = "rotate_vector_yxz"},
    Shape{.opcode = EffectOpcode::Jump},
};

// The first landing slows the bounce's z by a third.
constexpr std::array LandingShapes{
    Shape{.opcode = EffectOpcode::LoadImmediate, .value = 3},
    Shape{.opcode = EffectOpcode::ApplyOperator, .offset = VelocityZ, .op = EffectOperator::Divide},
};

// The original's sizes of each opcode (battle_effect.c: BTL_runEFEScript).
constexpr std::array<std::uint32_t, 18> OpcodeSizes{6, 6, 2, 10, 6, 2, 2, 10, 2,
                                                    6, 6, 6, 6,  6, 2, 2, 6,  12};

std::uint32_t sizeOf(const EffectInstruction& in) {
  return OpcodeSizes.at(static_cast<std::size_t>(in.opcode));
}

template <std::size_t N>
bool runMatches(std::span<const EffectInstruction> run, const std::array<Shape, N>& shapes) {
  return run.size() == N &&
         std::ranges::equal(run, shapes, [](const EffectInstruction& in, const Shape& shape) {
           return matches(in, shape);
         });
}

std::span<EffectInstruction> runFrom(std::vector<EffectInstruction>& instructions,
                                     std::uint32_t from, std::uint32_t to) {
  const auto first = std::ranges::find(instructions, from, &EffectInstruction::offset);
  const auto last = std::find_if(first, instructions.end(),
                                 [to](const EffectInstruction& in) { return in.offset >= to; });
  return {first, last};
}

EffectInstruction onVariable(const EffectInstruction& like, std::int16_t offset) {
  EffectInstruction in = like;
  in.variable = EffectVariable{.base = false, .offset = offset};
  return in;
}

EffectInstruction immediate(const EffectInstruction& like, std::int16_t value) {
  EffectInstruction in = like;
  in.value = value;
  return in;
}

EffectInstruction subOp(const EffectInstruction& like, std::string_view name,
                        std::uint8_t argCount) {
  EffectInstruction in = like;
  in.sub = std::string{name};
  in.argCount = argCount;
  return in;
}

} // namespace

bool aimDeadlyBomb(assets::EffectScript& script) {
  std::vector<EffectInstruction>& code = script.instructions;
  const std::span<EffectInstruction> original = runFrom(code, ThrowStart, ThrowEnd);
  const std::span<EffectInstruction> landing = runFrom(code, Landing, Landing + 12);
  if (!runMatches(original, ThrowShapes) || !runMatches(landing, LandingShapes)) {
    core::logWarning("effect/{}: not the original's throw, left as it is", script.move);
    return false;
  }
  landing[0].value = 1;
  landing[1].variable.offset = Phase;
  landing[1].op = EffectOperator::Add;

  const EffectInstruction& push = original[3];
  const EffectInstruction& pushValue = original[7];
  const EffectInstruction& sub = original[9];
  const EffectInstruction& load = original[10];
  const EffectInstruction& set = original[11];
  std::vector<EffectInstruction> aimed{
      original[0],
      original[1],
      onVariable(push, Position),
      immediate(pushValue, 4),
      immediate(pushValue, 12),
      subOp(sub, "copy_from_parent", 3),
      immediate(load, 256),
      onVariable(set, Rotation),
      onVariable(push, Velocity),
      subOp(sub, "get_target_position", 1),
      onVariable(push, Velocity),
      onVariable(push, Position),
      subOp(sub, "subtract_vectors", 2),
      onVariable(push, Velocity),
      immediate(pushValue, ThrowTicks),
      subOp(sub, "divide_vector", 2),
      immediate(load, ThrowUp),
      onVariable(set, VelocityY),
      original.back(),
  };
  std::uint32_t at = ThrowStart;
  for (EffectInstruction& in : aimed) {
    in.offset = at;
    at += sizeOf(in);
  }
  const auto first = code.begin() + (original.data() - code.data());
  const auto erased = code.erase(first, first + static_cast<std::ptrdiff_t>(original.size()));
  code.insert(erased, aimed.begin(), aimed.end());
  core::logDebug("effect/{}: the throw aims at the target and goes off on landing", script.move);
  return true;
}

} // namespace dwe::session
