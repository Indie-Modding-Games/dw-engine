#pragma once

#include <EffectRunner.hpp>
#include <EffectScript.hpp>

#include <array>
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

// The first instruction of a made-up technique of one instance: it spawns it (28 bytes, from the
// table at base+0x0010) at 0x0100.
inline constexpr std::string_view SpawnOneYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 1
  table: "base+0x0010"
  stride: 28
  ordinal: 0
)";
// SpawnOneYaml, then the instance's sub-effect ticks l_0120 and renders l_0122 (up to 0x0106).
std::string oneInstanceStartYaml();

// The made-up breath's hit check from 0x0200: the box at base+0x0020 against the bodies, on to
// l_0260 on a hit, else to the return at l_0250.
inline constexpr std::string_view BoxCheckYaml = R"(- label: "l_0200"
  at: "0x0200"
  op: push_address
  address: "base+0x0020"
- at: "0x0210"
  op: push_address
  address: "base+0x0000"
- at: "0x0220"
  op: sub
  sub: check_collision
  args:
    extent: "&base+0x0020"
    hit: "&base+0x0000"
- at: "0x0230"
  op: load_immediate
  value: 0
- at: "0x0240"
  op: branch_if
  variable: "base+0x0000"
  width: 4
  comparison: not_equal
  target: "l_0260"
- label: "l_0250"
  at: "0x0250"
  op: return
- label: "l_0260"
  at: "0x0260"
)";
// The variables the made-up breath and its thrower start at 0, after their instance table.
inline constexpr std::string_view ZeroVariablesYaml = R"(- at: "0x0014"
  kind: variable
  width: 4
  value: 0
- at: "0x001c"
  kind: variable
  width: 4
  value: 0
- at: "0x0020"
  kind: variable
  width: 4
  value: 0
- at: "0x0024"
  kind: variable
  width: 4
  value: 0
- at: "0x0028"
  kind: variable
  width: 4
  value: 0
)";

// The effect and script read from their YAML, which must read.
EffectScript readScript(std::string_view effectYaml, std::string_view scriptYaml);
EffectScript madeUpScript();
std::optional<EffectScript> extractedEffect(const std::filesystem::path& folder);

// Two fighters 1000 units apart on the console's x, facing each other: the attacker at the origin
// faces +x (rotation.vy 3072), the target faces -x (1024). Their nodes are their places. With
// `added`, the attacker is of a species a pack adds.
class TwoFighters : public EffectBodies {
public:
  explicit TwoFighters(std::string species, const assets::SpeciesEffects* added = nullptr)
      : species_(std::move(species)), added_(added) {}

  [[nodiscard]] std::optional<EffectBody> body(FighterId fighter) const override;
  [[nodiscard]] std::optional<EffectMatrix> node(FighterId fighter,
                                                 std::int32_t index) const override;
  [[nodiscard]] std::vector<FighterId> fighters() const override;
  [[nodiscard]] dwe::game::battle::Point
  ground(const dwe::game::battle::EffectVector& at) const override;

  static constexpr std::int32_t Distance = 1000;
  static constexpr std::int32_t FacingPlusX = 3072;
  static constexpr std::int32_t FacingMinusX = 1024;
  static constexpr std::int32_t Radius = 100;
  static constexpr std::int32_t Height = 300;
  static constexpr std::int32_t Joints = 20;

private:
  std::string species_;
  const assets::SpeciesEffects* added_;
};

// The attacker and the defender standing on the console's x and z, without nodes: the defender a
// square `size` wide and tall, the attacker one 100 wide. The battle's ground mirrors the console's
// z, as the game's does.
class StandingPair final : public EffectBodies {
public:
  // The attacker at x 1000, the defender at `defenderX` and a bystander as big at `bystanderX`.
  // The made-up breath's instance stays at the origin.
  StandingPair(std::int32_t defenderX, std::int32_t size,
               std::optional<std::int32_t> bystanderX = std::nullopt);
  // The attacker at `source` and the defender at `defender`, as x and z.
  StandingPair(std::array<std::int32_t, 2> source, std::array<std::int32_t, 2> defender,
               std::int32_t size);

  [[nodiscard]] std::optional<EffectBody> body(FighterId fighter) const override;
  [[nodiscard]] std::optional<EffectMatrix> node(FighterId /*fighter*/,
                                                 std::int32_t /*index*/) const override {
    return std::nullopt;
  }
  [[nodiscard]] std::vector<FighterId> fighters() const override;
  [[nodiscard]] dwe::game::battle::Point
  ground(const dwe::game::battle::EffectVector& at) const override;

private:
  struct Standing {
    std::int32_t x = 0;
    std::int32_t z = 0;
    std::int32_t size = 0;
  };
  std::vector<Standing> standing_;
};

constexpr std::int32_t Wide = 4000;
constexpr std::int32_t FarOff = 100000;

// The made-up breath with its instance at the origin and a check box of no size (the instance's
// place at instance+4 and the extent at base+0x20, which the breath leaves unset); with `line`, its
// check is a line to the source instead, or the box asked through find_hit_entity.
// With `goesOn`, a hit no longer ends it: it checks on every frame until it gives up.
enum class BreathCheck : std::uint8_t { Box, Line, Find };
EffectScript placedBreath(BreathCheck check, bool goesOn = false);
// One frame of the made-up breath with its line check, touching `bodies`.
void runLineBreath(EffectRunner& runner, const EffectBodies& bodies);

} // namespace dwe::game::battle::effect_tests
