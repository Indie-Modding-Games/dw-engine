#include <dwe/assets/effect_script.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/battle/effect_runner.hpp>
#include <dwe/session/effect_fixes.hpp>
#include <dwe/test_support/user_assets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using dwe::assets::EffectInstruction;
using dwe::assets::EffectOpcode;
using dwe::assets::EffectOperator;
using dwe::assets::EffectScript;
using dwe::game::battle::EffectBodies;
using dwe::game::battle::EffectBody;
using dwe::game::battle::EffectMatrix;
using dwe::game::battle::EffectRunner;
using dwe::game::battle::EffectSounds;
using dwe::game::battle::FighterId;

EffectInstruction op(EffectOpcode opcode, std::uint32_t at = 0) {
  EffectInstruction in;
  in.offset = at;
  in.opcode = opcode;
  return in;
}
EffectInstruction value(EffectOpcode opcode, std::int16_t value, std::uint32_t at = 0) {
  EffectInstruction in = op(opcode, at);
  in.value = value;
  return in;
}
EffectInstruction on(EffectOpcode opcode, std::int16_t offset,
                     EffectOperator how = EffectOperator::Set) {
  EffectInstruction in = op(opcode);
  in.op = how;
  in.variable.offset = offset;
  return in;
}
EffectInstruction sub(std::string name, std::uint8_t args) {
  EffectInstruction in = op(EffectOpcode::SubOp);
  in.sub = std::move(name);
  in.argCount = args;
  return in;
}
EffectInstruction jump(std::int32_t target) {
  EffectInstruction in = op(EffectOpcode::Jump);
  in.target = target;
  return in;
}

// The original's throw and first landing, at their offsets.
EffectScript originalThrow() {
  std::vector<EffectInstruction> code{
      op(EffectOpcode::LoadVariable),
      on(EffectOpcode::ApplyOperator, 0),
      value(EffectOpcode::PushImmediate, 0),
      on(EffectOpcode::PushAddress, 0x04),
      on(EffectOpcode::PushAddress, 0x10),
      sub("get_source_bone_transform", 3),
      on(EffectOpcode::PushAddress, 0x04),
      value(EffectOpcode::PushImmediate, 4),
      value(EffectOpcode::PushImmediate, 12),
      sub("copy_from_parent", 3),
      value(EffectOpcode::LoadImmediate, 256),
      on(EffectOpcode::ApplyOperator, 0x10),
      value(EffectOpcode::LoadImmediate, 2048),
      on(EffectOpcode::ApplyOperator, 0x14, EffectOperator::Add),
      value(EffectOpcode::LoadImmediate, 0),
      on(EffectOpcode::ApplyOperator, 0x24),
      value(EffectOpcode::LoadImmediate, 0),
      on(EffectOpcode::ApplyOperator, 0x28),
      value(EffectOpcode::LoadImmediate, 100),
      on(EffectOpcode::ApplyOperator, 0x2C),
      on(EffectOpcode::PushAddress, 0x10),
      on(EffectOpcode::PushAddress, 0x24),
      sub("rotate_vector_yxz", 2),
      jump(0x0C54),
  };
  std::uint32_t at = 0x0880;
  for (EffectInstruction& in : code) {
    in.offset = at;
    at += in.opcode == EffectOpcode::SubOp ? 2 : 6;
  }
  code.push_back(value(EffectOpcode::LoadImmediate, 200, 0x0904));
  EffectInstruction slow = value(EffectOpcode::LoadImmediate, 3);
  slow.offset = 0x0982;
  EffectInstruction divide = on(EffectOpcode::ApplyOperator, 0x2C, EffectOperator::Divide);
  divide.offset = 0x0988;
  code.push_back(slow);
  code.push_back(divide);
  code.push_back(op(EffectOpcode::Return, 0x098E));
  EffectScript script;
  script.move = "deadly_bomb";
  script.instructions = std::move(code);
  return script;
}

bool usesSub(const EffectScript& script, std::string_view name) {
  return std::ranges::any_of(script.instructions,
                             [name](const EffectInstruction& in) { return in.sub == name; });
}

class Quiet final : public EffectSounds {
public:
  void play(std::size_t /*slot*/, std::int32_t /*sound*/) override {}
  std::optional<std::int64_t> playHeld(std::size_t /*slot*/, std::int32_t /*sound*/) override {
    return std::nullopt;
  }
  void stop(std::int64_t /*voice*/) override {}
};

// The caster at the origin facing +x and its target `distance` ahead, facing it.
class Pair final : public EffectBodies {
public:
  Pair(std::string species, std::int32_t distance)
      : species_(std::move(species)), distance_(distance) {}

  [[nodiscard]] std::optional<EffectBody> body(FighterId fighter) const override {
    if (fighter > 1) {
      return std::nullopt;
    }
    return EffectBody{.species = species_,
                      .location = {.x = fighter == 0 ? 0 : distance_, .y = 0, .z = 0},
                      .rotationY = fighter == 0 ? 3072 : 1024,
                      .radius = 100,
                      .height = 300,
                      .standing = true};
  }
  [[nodiscard]] std::optional<EffectMatrix> node(FighterId fighter,
                                                 std::int32_t /*index*/) const override {
    const std::optional<EffectBody> place = body(fighter);
    if (!place) {
      return std::nullopt;
    }
    EffectMatrix out;
    out.t = place->location;
    out.t.y = -150;
    return out;
  }
  [[nodiscard]] std::vector<FighterId> fighters() const override { return {0, 1}; }
  [[nodiscard]] dwe::game::battle::Point
  ground(const dwe::game::battle::EffectVector& at) const override {
    return {.x = at.x, .z = at.z};
  }

private:
  std::string species_;
  std::int32_t distance_ = 0;
};

std::optional<EffectScript> extractedDeadlyBomb() {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    return std::nullopt;
  }
  const auto read = [](const std::filesystem::path& path) {
    std::ifstream in{path};
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
  };
  const std::filesystem::path folder = *content / "base" / "effect" / "deadly_bomb";
  const auto effect = dwe::core::parseYaml(read(folder / "effect.yaml"));
  const auto script = dwe::core::parseYaml(read(folder / "script.yaml"));
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto parsed = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(parsed.has_value(), (parsed ? std::string{} : parsed.error().message));
  return std::move(*parsed);
}

bool hitsTarget(const EffectScript& script, std::int32_t distance) {
  REQUIRE_FALSE(script.boneOffsets.empty());
  REQUIRE_FALSE(script.boneOffsets.begin()->second.empty());
  Quiet sounds;
  EffectRunner runner{sounds};
  const Pair bodies{script.boneOffsets.begin()->second.front().species, distance};
  runner.setBodies(bodies);
  runner.touchBodies(true);
  const std::size_t slot = runner.load(script);
  runner.start(slot, 0, 1);
  for (int frame = 0; frame < 120; ++frame) {
    runner.tick();
    if (std::ranges::any_of(runner.touched(),
                            [](const auto& touch) { return touch.fighter == 1; })) {
      return true;
    }
  }
  return false;
}

} // namespace

TEST_CASE("the aimed Deadly Bomb throws at the target and checks for a hit on landing") {
  EffectScript script = originalThrow();
  REQUIRE(dwe::session::aimDeadlyBomb(script));
  CHECK(usesSub(script, "get_target_position"));
  CHECK(usesSub(script, "subtract_vectors"));
  CHECK(usesSub(script, "divide_vector"));
  CHECK_FALSE(usesSub(script, "rotate_vector_yxz"));
  const auto landing = script.instructionAt(0x0988);
  REQUIRE(landing.has_value());
  CHECK(script.instructions.at(*landing).variable.offset == 0x1C);
  CHECK(script.instructions.at(*landing).op == EffectOperator::Add);
  CHECK(script.instructionAt(0x0904).has_value());
  CHECK(std::ranges::is_sorted(script.instructions, {}, &EffectInstruction::offset));
  // A script that is not the original's is left alone.
  CHECK_FALSE(dwe::session::aimDeadlyBomb(script));
  EffectScript other = originalThrow();
  other.instructions.at(18).value = 120;
  const EffectScript before = other;
  CHECK_FALSE(dwe::session::aimDeadlyBomb(other));
  CHECK(other.instructions.size() == before.instructions.size());
}

TEST_CASE("the user's disc, extracted: Deadly Bomb hits an enemy that stood still") {
  std::optional<EffectScript> original = extractedDeadlyBomb();
  if (!original) {
    MESSAGE("DWE_CONTENT is not set: skipping Deadly Bomb on extracted content");
    return;
  }
  // The original lobs the bomb about 1470 ahead and checks only after its bounces: an enemy 700
  // away is never touched.
  CHECK_FALSE(hitsTarget(*original, 700));
  EffectScript aimed = *original;
  REQUIRE(dwe::session::aimDeadlyBomb(aimed));
  for (const std::int32_t distance : {500, 700, 1100}) {
    CAPTURE(distance);
    CHECK(hitsTarget(aimed, distance));
  }
}
