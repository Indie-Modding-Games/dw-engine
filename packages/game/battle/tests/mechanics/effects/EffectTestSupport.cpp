#include "EffectTestSupport.hpp"

#include <CoreYaml.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::game::battle::effect_tests {

namespace {

constexpr std::string_view ScriptYaml = R"(start_script:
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
- label: "l_0200"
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
  op: push_immediate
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

std::string fileText(const std::filesystem::path& path) {
  std::ifstream in{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

} // namespace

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
  return readScript(EffectYaml, ScriptYaml);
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

EffectScript placedBreath(BreathCheck check, bool goesOn) {
  std::string checked{ScriptYaml};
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
  const std::string script = checked + R"(- at: "0x0014"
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
  const auto effect = dwe::core::parseYaml(EffectYaml);
  const auto parsed = dwe::core::parseYaml(script);
  REQUIRE(effect.has_value());
  REQUIRE(parsed.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *parsed);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  return std::move(*read);
}

} // namespace dwe::game::battle::effect_tests
