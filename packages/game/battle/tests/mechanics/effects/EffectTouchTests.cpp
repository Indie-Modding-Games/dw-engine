#include <BattleFlights.hpp>
#include <CoreOriginalMath.hpp>
#include <CoreYaml.hpp>
#include <EffectRunner.hpp>
#include <EffectScript.hpp>
#include <RulesetRandom.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "EffectTestSupport.hpp"

using dwe::assets::EffectScript;
using dwe::game::battle::EffectRunner;
using dwe::game::battle::effect_tests::BreathCheck;
using dwe::game::battle::effect_tests::EffectYaml;
using dwe::game::battle::effect_tests::FarOff;
using dwe::game::battle::effect_tests::placedBreath;
using dwe::game::battle::effect_tests::Recorded;
using dwe::game::battle::effect_tests::RecordingSounds;
using dwe::game::battle::effect_tests::StandingPair;
using dwe::game::battle::effect_tests::Wide;

TEST_CASE("touching bodies, an effect's box check hits a fighter in reach and not one far off") {
  for (const auto& [defenderX, hits] : {std::pair{0, true}, std::pair{FarOff, false}}) {
    RecordingSounds sounds;
    EffectRunner runner{sounds};
    const StandingPair bodies{defenderX, Wide};
    runner.setBodies(bodies);
    runner.touchBodies(true);
    const std::size_t slot = runner.load(placedBreath(BreathCheck::Box));
    runner.start(slot, 0, 1);
    sounds.log.clear();
    runner.tick();
    // aabb.c: findAABBHitEntity: the fighter's box around the instance, the attacker never itself.
    REQUIRE(runner.touched().size() == (hits ? 1U : 0U));
    if (hits) {
      // The hit is registered at the instance, at the origin (BTL_applyBoxAttackHit's
      // addAttackObject).
      const dwe::game::battle::EffectTouch& touch = runner.touched().front();
      CHECK(touch.fighter == 1);
      CHECK(touch.at.x == 0);
      CHECK(touch.at.z == 0);
    }
    CHECK((sounds.log ==
           std::vector<Recorded>{{"play", 16}, {"stop", RecordingSounds::HeldVoice}}) == hits);
  }
}

TEST_CASE("find_hit_entity says whether its box touches a fighter, marking nobody, live or "
          "touching bodies") {
  for (const auto& [defenderX, finds, probe] :
       {std::tuple{0, true, true}, std::tuple{FarOff, false, true}, std::tuple{0, true, false},
        std::tuple{FarOff, false, false}}) {
    RecordingSounds sounds;
    EffectRunner runner{sounds};
    const StandingPair bodies{defenderX, Wide};
    runner.setBodies(bodies);
    // Live too: it decides no hit, so every one of Drill Spin's rocks ends on reaching its target.
    runner.touchBodies(probe);
    const std::size_t slot = runner.load(placedBreath(BreathCheck::Find));
    runner.start(slot, 0, 1);
    sounds.log.clear();
    runner.tick();
    // battle_main.c: BTL_findHitEntity: the same box as check_collision; the hit is left to the
    // script (a flight probe now lands on these effects instead of falling back to its speed).
    CHECK(runner.touched().empty());
    CHECK((sounds.log ==
           std::vector<Recorded>{{"play", 16}, {"stop", RecordingSounds::HeldVoice}}) == finds);
  }
}

TEST_CASE("touching bodies, a line check hits the fighter on its body toward the source") {
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  // The source stands at x 1000 and the instance at the origin: the line crosses a defender of
  // radius 50 at x 500.
  const StandingPair bodies{500, 50};
  runner.setBodies(bodies);
  runner.touchBodies(true);
  const std::size_t slot = runner.load(placedBreath(BreathCheck::Line));
  runner.start(slot, 0, 1);
  runner.tick();
  // BTL_applyLineAttackHit registers the hit at BTL_calculateAttackHitPosition: the defender's
  // radius from its root toward the source, at its height.
  CHECK(runner.touched() ==
        std::vector<dwe::game::battle::EffectTouch>{{.fighter = 1,
                                                     .at = {.x = 550, .y = -50, .z = 0},
                                                     .onBody = true,
                                                     .committed = std::nullopt}});
}

TEST_CASE("a scripted flight lands on the frame the move's effect touches the defender") {
  const auto source = [](std::string_view move) -> std::optional<EffectScript> {
    if (move != "made_up_breath") {
      return std::nullopt;
    }
    return placedBreath(BreathCheck::Box);
  };
  const StandingPair near{0, Wide};
  const StandingPair far{FarOff, Wide};
  const dwe::game::battle::ScriptedFlights nearFlights{source, near};
  const dwe::game::battle::ScriptedFlights farFlights{source, far};
  const std::optional<dwe::game::battle::EffectLanding> landing =
      nearFlights.landing("made_up_breath", 0, 1, std::nullopt);
  REQUIRE(landing.has_value());
  CHECK(landing->frame == 0);
  // The point of the hit on the battle's ground: the box check's instance at the origin.
  CHECK(landing->at == std::optional{dwe::game::battle::Point{.x = 0, .z = 0}});
  // The breath gives up on its third frame without touching anyone.
  CHECK_FALSE(farFlights.landing("made_up_breath", 0, 1, std::nullopt).has_value());
  CHECK_FALSE(nearFlights.landing("no_effect", 0, 1, std::nullopt).has_value());
  CHECK_FALSE(nearFlights.landing("made_up_breath", 1, 1, std::nullopt).has_value());
}

TEST_CASE("a scripted flight keeps the later contacts of a check that runs over several frames") {
  // battle_effect.c: Dynamite Kick's apply_line_hit runs on four frames whatever it finds: a
  // fighter that blocked the first contact (BTL_tickAttackHits clears its isHit) is touched again
  // on the next ones. The made-up breath that goes on after its hit checks frames 0 and 1.
  const auto source = [](std::string_view move) -> std::optional<EffectScript> {
    if (move == "made_up_breath") {
      return placedBreath(BreathCheck::Line);
    }
    if (move == "made_up_kick") {
      return placedBreath(BreathCheck::Line, true);
    }
    return std::nullopt;
  };
  const StandingPair near{500, 50};
  const dwe::game::battle::ScriptedFlights flights{source, near};
  const std::optional<dwe::game::battle::EffectLanding> kick =
      flights.landing("made_up_kick", 0, 1, std::nullopt);
  REQUIRE(kick.has_value());
  CHECK(kick->frame == 0);
  CHECK(kick->laterContacts == std::vector<std::int32_t>{1});
  // The breath ends on its hit: one contact, on the same frame.
  const std::optional<dwe::game::battle::EffectLanding> breath =
      flights.landing("made_up_breath", 0, 1, std::nullopt);
  REQUIRE(breath.has_value());
  CHECK(breath->frame == 0);
  CHECK(breath->laterContacts.empty());
}

// A made-up thrower: its first sub-effect waits two frames, then spawns a second one that checks
// the box each frame and ends on a hit, the way Spit Fire throws its fireball.
constexpr std::string_view ThrowerYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 2
  table: "base+0x0010"
  stride: 8
  ordinal: 0
- at: "0x0110"
  op: push_address
  address: "base+0x0300"
- at: "0x0120"
  op: push_address
  address: "base+0x0250"
- at: "0x0130"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0300"
    render_script: "l_0250"
- at: "0x0140"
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
  op: load_immediate
  value: -1
- at: "0x0270"
  op: apply_operator
  variable: "instance+0x0000"
  width: 4
  operator: set
- at: "0x0280"
  op: return
- label: "l_0300"
  at: "0x0300"
  op: load_immediate
  value: 2
- at: "0x0310"
  op: branch_if
  variable: "instance+0x0000"
  width: 4
  comparison: less
  target: "l_0250"
- at: "0x0320"
  op: spawn
  count: 2
  table: "base+0x0010"
  stride: 8
  ordinal: 0
- at: "0x0330"
  op: push_address
  address: "base+0x0200"
- at: "0x0340"
  op: push_address
  address: "base+0x0250"
- at: "0x0350"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0200"
    render_script: "l_0250"
- at: "0x0360"
  op: return
init_script:
- label: "init"
  at: "0x0370"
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
- at: "0x0014"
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

TEST_CASE(
    "a touch by a part the effect spawned is committed from that spawn, its own part's never") {
  // battle_main.c: BTL_removeMoveEffect stops the sub-effect BTL_startEFE returned (the first
  // spawn); a sub-effect it spawned runs on (measured: Spit Fire's fireball, spawned 29 of 53
  // frames in, still lands 84 damage after the partner is hit).
  const auto source = [](std::string_view move) -> std::optional<EffectScript> {
    if (move == "made_up_breath") {
      return placedBreath(BreathCheck::Box);
    }
    if (move != "made_up_thrower") {
      return std::nullopt;
    }
    const auto effect = dwe::core::parseYaml(EffectYaml);
    const auto parsed = dwe::core::parseYaml(ThrowerYaml);
    REQUIRE(effect.has_value());
    REQUIRE(parsed.has_value());
    auto read = dwe::assets::readEffectScript(*effect, *parsed);
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
    return std::move(*read);
  };
  const StandingPair near{0, Wide};
  const dwe::game::battle::ScriptedFlights flights{source, near};
  const std::optional<dwe::game::battle::EffectLanding> thrown =
      flights.landing("made_up_thrower", 0, 1, std::nullopt);
  REQUIRE(thrown.has_value());
  CHECK(thrown->frame == 1);
  CHECK(thrown->committed == std::optional<std::int32_t>{1});
  const std::optional<dwe::game::battle::EffectLanding> breath =
      flights.landing("made_up_breath", 0, 1, std::nullopt);
  REQUIRE(breath.has_value());
  CHECK_FALSE(breath->committed.has_value());
}

TEST_CASE("a scripted flight aimed at one fighter touches a bystander in its reach") {
  // battle_effect.c: the hit checks go through every fighter but the source (findAABBHitEntity):
  // the breath aimed at a fighter far off still hits one standing where it bursts.
  const auto source = [](std::string_view move) -> std::optional<EffectScript> {
    if (move != "made_up_breath") {
      return std::nullopt;
    }
    return placedBreath(BreathCheck::Box);
  };
  const StandingPair inReach{FarOff, Wide, 0};
  const StandingPair offToo{FarOff, Wide, FarOff};
  const dwe::game::battle::ScriptedFlights flights{source, inReach};
  const dwe::game::battle::ScriptedFlights missing{source, offToo};
  const std::optional<dwe::game::battle::EffectLanding> landing =
      flights.landingOn("made_up_breath", 0, 1, 2, std::nullopt);
  REQUIRE(landing.has_value());
  CHECK(landing->frame == 0);
  CHECK_FALSE(missing.landingOn("made_up_breath", 0, 1, 2, std::nullopt).has_value());
  // The aimed fighter is no bystander: landing() answers for it.
  CHECK_FALSE(flights.landingOn("made_up_breath", 0, 1, 1, std::nullopt).has_value());
  CHECK_FALSE(flights.landing("made_up_breath", 0, 1, std::nullopt).has_value());
}
