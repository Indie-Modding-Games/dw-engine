#include "EffectTestSupport.hpp"

#include <CoreYaml.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::game::battle::effect_tests {

namespace {

constexpr std::string_view BreathStart = R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 2
  table: "base+0x0010"
  stride: 8
  ordinal: 0
- at: "0x0110"
  op: push_address
  address: "base+0x0190"
- at: "0x0120"
  op: push_address
  address: "base+0x0250"
- at: "0x0130"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0190"
    render_script: "l_0250"
- at: "0x0140"
  op: push_immediate
  value: 1
- at: "0x0150"
  op: sub
  sub: play_sound
  args:
    sound: 1
- at: "0x0160"
  op: push_immediate
  value: 18
- at: "0x0170"
  op: sub
  sub: play_sound
  args:
    sound: 18
- at: "0x0180"
  op: return
- label: "l_0190"
  at: "0x0190"
  op: load_immediate
  value: 3
- at: "0x01a0"
  op: branch_if
  variable: "instance+0x0000"
  width: 4
  comparison: less
  target: "l_0200"
- at: "0x01b0"
  op: push_immediate
  value: 15
- at: "0x01c0"
  op: sub
  sub: play_sound
  args:
    sound: 15
- at: "0x01d0"
  op: load_immediate
  value: -1
- at: "0x01e0"
  op: apply_operator
  variable: "instance+0x0000"
  width: 4
  operator: set
- at: "0x01f0"
  op: return
)";
constexpr std::string_view BreathEnd = R"(  op: push_immediate
  value: 16
- at: "0x0270"
  op: sub
  sub: play_sound
  args:
    sound: 16
- at: "0x0280"
  op: load_immediate
  value: -1
- at: "0x0290"
  op: apply_operator
  variable: "instance+0x0000"
  width: 4
  operator: set
- at: "0x02a0"
  op: return
init_script:
- label: "init"
  at: "0x02b0"
  op: stop
data:
- at: "0x0000"
  kind: variable
  width: 4
  value: 0
- at: "0x0010"
  kind: instances
  count: 2
  stride: 8
  free: true
)";

// The breath's box check, and a line check in its place (apply_line_hit: from the instance to the
// source, its height at base+0x20).
constexpr std::string_view BoxCheck = R"(- at: "0x0220"
  op: sub
  sub: check_collision
  args:
    extent: "&base+0x0020"
    hit: "&base+0x0000"
)";
constexpr std::string_view LineCheck = R"(- at: "0x0218"
  op: push_address
  address: "base+0x0024"
- at: "0x0220"
  op: sub
  sub: apply_line_hit
  args:
    height: "&base+0x0020"
    hit: "&base+0x0000"
    unused: "&base+0x0024"
)";

// The breath's pushes and box check (after l_0200's label), and the same box asked through
// BTL_findHitEntity (found, mode 0, extent), which only says whether someone not hit yet is in it.
constexpr std::string_view BoxPushes = R"(  op: push_address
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
)";
constexpr std::string_view FindCheck = R"(  op: push_address
  address: "base+0x0000"
- at: "0x0208"
  op: push_immediate
  value: 0
- at: "0x0210"
  op: push_address
  address: "base+0x0020"
- at: "0x0220"
  op: sub
  sub: find_hit_entity
  args:
    found: "&base+0x0000"
    mode: 0
    extent: "&base+0x0020"
)";

std::string breathYaml() {
  return std::string{BreathStart} + std::string{BoxCheckYaml} + std::string{BreathEnd};
}

std::string fileText(const std::filesystem::path& path) {
  std::ifstream in{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

} // namespace

std::string oneInstanceStartYaml() {
  return std::string{SpawnOneYaml} + R"(- at: "0x0102"
  op: push_address
  address: "base+0x0120"
- at: "0x0104"
  op: push_address
  address: "base+0x0122"
- at: "0x0106"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0120"
    render_script: "l_0122"
)";
}

EffectScript readScript(std::string_view effectYaml, std::string_view scriptYaml) {
  const auto effect = dwe::core::parseYaml(effectYaml);
  const auto script = dwe::core::parseYaml(scriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE_MESSAGE(script.has_value(), (script ? std::string{} : script.error().message));
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  return std::move(*read);
}

EffectScript madeUpScript() {
  return readScript(EffectYaml, breathYaml());
}

std::optional<EffectScript> extractedEffect(const std::filesystem::path& folder) {
  const auto effect = dwe::core::parseYaml(fileText(folder / "effect.yaml"));
  const auto script = dwe::core::parseYaml(fileText(folder / "script.yaml"));
  if (!effect || !script) {
    return std::nullopt;
  }
  auto read = dwe::assets::readEffectScript(*effect, *script);
  if (!read) {
    MESSAGE(folder.string() << ": " << read.error().message);
    return std::nullopt;
  }
  return std::move(*read);
}

std::optional<EffectBody> TwoFighters::body(FighterId fighter) const {
  if (fighter > 1) {
    return std::nullopt;
  }
  const bool attacker = fighter == 0;
  return EffectBody{.species = species_,
                    .location = {.x = attacker ? 0 : Distance, .y = 0, .z = 0},
                    .rotationY = attacker ? FacingPlusX : FacingMinusX,
                    .radius = Radius,
                    .height = Height,
                    .standing = true,
                    .joints = Joints,
                    .effects = attacker ? added_ : nullptr};
}

std::optional<EffectMatrix> TwoFighters::node(FighterId fighter, std::int32_t /*index*/) const {
  return body(fighter).transform([](const EffectBody& place) {
    EffectMatrix out;
    out.t = place.location;
    out.t.y = -place.height / 2;
    return out;
  });
}

std::vector<FighterId> TwoFighters::fighters() const {
  return {0, 1};
}

dwe::game::battle::Point TwoFighters::ground(const dwe::game::battle::EffectVector& at) const {
  return {.x = at.x, .z = at.z};
}

StandingPair::StandingPair(std::int32_t defenderX, std::int32_t size,
                           std::optional<std::int32_t> bystanderX)
    : standing_{{.x = 1000, .z = 0, .size = 100}, {.x = defenderX, .z = 0, .size = size}} {
  if (bystanderX) {
    standing_.push_back({.x = *bystanderX, .z = 0, .size = size});
  }
}

StandingPair::StandingPair(std::array<std::int32_t, 2> source, std::array<std::int32_t, 2> defender,
                           std::int32_t size)
    : standing_{{.x = source[0], .z = source[1], .size = 100},
                {.x = defender[0], .z = defender[1], .size = size}} {}

std::optional<EffectBody> StandingPair::body(FighterId fighter) const {
  if (fighter >= standing_.size()) {
    return std::nullopt;
  }
  const Standing& at = standing_[fighter];
  return EffectBody{.species = "hero",
                    .location = {.x = at.x, .y = 0, .z = at.z},
                    .rotationY = 0,
                    .radius = at.size,
                    .height = at.size,
                    .standing = true};
}

std::vector<FighterId> StandingPair::fighters() const {
  std::vector<FighterId> all(standing_.size());
  std::iota(all.begin(), all.end(), FighterId{0});
  return all;
}

dwe::game::battle::Point StandingPair::ground(const dwe::game::battle::EffectVector& at) const {
  return {.x = at.x, .z = -at.z};
}

EffectScript placedBreath(BreathCheck check, bool goesOn) {
  std::string checked = breathYaml();
  if (goesOn) {
    constexpr std::string_view EndsOnHit = R"(- at: "0x0280"
  op: load_immediate
  value: -1
- at: "0x0290"
  op: apply_operator
  variable: "instance+0x0000"
  width: 4
  operator: set
)";
    checked.erase(checked.find(EndsOnHit), EndsOnHit.size());
  }
  if (check == BreathCheck::Line) {
    checked.replace(checked.find(BoxCheck), BoxCheck.size(), LineCheck);
  } else if (check == BreathCheck::Find) {
    checked.replace(checked.find(BoxPushes), BoxPushes.size(), FindCheck);
  }
  const std::string script = checked + std::string{ZeroVariablesYaml};
  return readScript(EffectYaml, script);
}

void runLineBreath(EffectRunner& runner, const EffectBodies& bodies) {
  runner.setBodies(bodies);
  runner.touchBodies(true);
  const std::size_t slot = runner.load(placedBreath(BreathCheck::Line));
  runner.start(slot, 0, 1);
  runner.tick();
}

} // namespace dwe::game::battle::effect_tests
