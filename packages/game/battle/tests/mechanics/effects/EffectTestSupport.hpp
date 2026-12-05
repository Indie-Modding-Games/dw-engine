#pragma once

#include <EffectRunner.hpp>
#include <EffectScript.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// What the effect runner's tests share: the recorded sounds, the made-up breath, the extracted
// effects and the fighters the effects read.
namespace dwe::game::battle::effect_tests {

using dwe::assets::EffectScript;
using dwe::game::battle::EffectBodies;
using dwe::game::battle::EffectBody;
using dwe::game::battle::EffectMatrix;
using dwe::game::battle::EffectSounds;
using dwe::game::battle::FighterId;

// A made-up technique: it starts with sound 1 and the held sound 0x12, then a sub-effect that
// checks for a hit each frame (sound 16 and the end on a hit) and gives up on frame 3 (sound 15).
constexpr std::string_view EffectYaml = R"(move: "made_up_breath"
header:
  sub_effect_count: 3
)";

struct Recorded {
  std::string kind;
  std::int64_t value = 0;
  bool operator==(const Recorded&) const = default;
};

class RecordingSounds final : public EffectSounds {
public:
  void play(std::size_t /*slot*/, std::int32_t sound) override {
    log.push_back({.kind = "play", .value = sound});
  }
  std::optional<std::int64_t> playHeld(std::size_t /*slot*/, std::int32_t sound) override {
    log.push_back({.kind = "held", .value = sound});
    return HeldVoice;
  }
  void stop(std::int64_t voice) override { log.push_back({.kind = "stop", .value = voice}); }

  static constexpr std::int64_t HeldVoice = 7;
  std::vector<Recorded> log;
};

// The effect and script read from their YAML, which must read.
EffectScript readScript(std::string_view effectYaml, std::string_view scriptYaml);
EffectScript madeUpScript();
std::optional<EffectScript> extractedEffect(const std::filesystem::path& folder);

// Two fighters 1000 units apart on the console's x, facing each other: the attacker at the origin
// faces +x (rotation.vy 3072), the target faces -x (1024). Their nodes are their places.
class TwoFighters final : public EffectBodies {
public:
  explicit TwoFighters(std::string species) : species_(std::move(species)) {}

  [[nodiscard]] std::optional<EffectBody> body(FighterId fighter) const override {
    if (fighter > 1) {
      return std::nullopt;
    }
    EffectBody out{.species = species_,
                   .location = {.x = fighter == 0 ? 0 : Distance, .y = 0, .z = 0},
                   .rotationY = fighter == 0 ? FacingPlusX : FacingMinusX,
                   .radius = Radius,
                   .height = Height,
                   .standing = true};
    return out;
  }
  [[nodiscard]] std::optional<EffectMatrix> node(FighterId fighter,
                                                 std::int32_t /*index*/) const override {
    const std::optional<EffectBody> place = body(fighter);
    if (!place) {
      return std::nullopt;
    }
    EffectMatrix out;
    out.t = place->location;
    out.t.y = -Height / 2;
    return out;
  }
  [[nodiscard]] std::vector<FighterId> fighters() const override { return {0, 1}; }
  [[nodiscard]] dwe::game::battle::Point
  ground(const dwe::game::battle::EffectVector& at) const override {
    return {.x = at.x, .z = at.z};
  }

  static constexpr std::int32_t Distance = 1000;
  static constexpr std::int32_t FacingPlusX = 3072;
  static constexpr std::int32_t FacingMinusX = 1024;
  static constexpr std::int32_t Radius = 100;
  static constexpr std::int32_t Height = 300;

private:
  std::string species_;
};

// The attacker and the defender standing on the console's x: the defender at `defenderX` with a
// square `size` wide and tall, the attacker at 1000 with one 100 wide. The made-up breath's
// instance stays at the origin.
class StandingPair final : public dwe::game::battle::EffectBodies {
public:
  StandingPair(std::int32_t defenderX, std::int32_t size,
               std::optional<std::int32_t> bystanderX = std::nullopt)
      : defenderX_(defenderX), size_(size), bystanderX_(bystanderX) {}

  [[nodiscard]] std::optional<dwe::game::battle::EffectBody>
  body(dwe::game::battle::FighterId fighter) const override {
    if (fighter > (bystanderX_ ? 2U : 1U)) {
      return std::nullopt;
    }
    const std::int32_t x = fighter == 0 ? 1000 : fighter == 1 ? defenderX_ : *bystanderX_;
    return dwe::game::battle::EffectBody{.species = "hero",
                                         .location = {.x = x, .y = 0, .z = 0},
                                         .rotationY = 0,
                                         .radius = fighter == 0 ? 100 : size_,
                                         .height = fighter == 0 ? 100 : size_,
                                         .standing = true};
  }
  [[nodiscard]] std::optional<dwe::game::battle::EffectMatrix>
  node(dwe::game::battle::FighterId /*fighter*/, std::int32_t /*index*/) const override {
    return std::nullopt;
  }
  [[nodiscard]] std::vector<dwe::game::battle::FighterId> fighters() const override {
    if (bystanderX_) {
      return {0, 1, 2};
    }
    return {0, 1};
  }
  // The battle's ground mirrors the console's z, as the game's does.
  [[nodiscard]] dwe::game::battle::Point
  ground(const dwe::game::battle::EffectVector& at) const override {
    return {.x = at.x, .z = -at.z};
  }

private:
  std::int32_t defenderX_;
  std::int32_t size_;
  std::optional<std::int32_t> bystanderX_;
};

constexpr std::int32_t Wide = 4000;
constexpr std::int32_t FarOff = 100000;

// The made-up breath with its instance at the origin and a check box of no size (the instance's
// place at instance+4 and the extent at base+0x20, which the breath leaves unset); with `line`, its
// check is a line to the source instead, or the box asked through find_hit_entity.
// With `goesOn`, a hit no longer ends it: it checks on every frame until it gives up.
enum class BreathCheck : std::uint8_t { Box, Line, Find };
EffectScript placedBreath(BreathCheck check, bool goesOn = false);

} // namespace dwe::game::battle::effect_tests
