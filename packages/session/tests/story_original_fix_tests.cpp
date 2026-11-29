#include <dwe/game/story/story_runner.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_scenes.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

#include "story_lua_fixture.hpp"
#include "story_patch_fixture.hpp"

namespace {

using story_patch::PatchPacks;
using story_play::Played;
using story_play::SectionRef;
using story_play::StoryPlay;

// The orders the patches give that the recorded state does not take: each is recorded by name.
void recordOrders(StoryPlay& play) {
  for (const std::string_view order :
       {"set_dialog_owner", "show_textbox", "fadeout_hud", "start_battle", "store_partner_species",
        "store_species_type", "entity_walk_to", "play_sound", "warp_to", "call_routine"}) {
    if (play.vm().api().isPublished(dwe::session::StoryNamespace, order)) {
      continue;
    }
    REQUIRE(play.vm().api().publish(dwe::session::StoryNamespace, order,
                                    story_play::recordedCall(play.recorder(), std::string{order})));
  }
}

bool ran(const Played& played, std::string_view event) {
  return std::ranges::contains(played.events, std::string{event});
}

// A stand-in for story/<script>.lua whose sections set trigger 1, so the tests tell the original
// ran.
std::string standIn(std::uint16_t script, std::initializer_list<std::uint16_t> sections) {
  std::string module = std::format(
      "-- dwx lua 3: a module of the tests\nlocal story <const> = story\nreturn {{ script = {}, "
      "sections = {{\n",
      script);
  for (const std::uint16_t section : sections) {
    module += std::format("  [{}] = function()\n    story.set_trigger(1)\n    return story.ENDED\n"
                          "  end,\n",
                          section);
  }
  return module + "} }\n";
}

Played play(const PatchPacks& packs, SectionRef section,
            std::initializer_list<std::int64_t> triggers = {},
            std::initializer_list<std::pair<std::int64_t, std::int64_t>> variables = {}) {
  StoryPlay story{packs.files()};
  recordOrders(story);
  for (const std::int64_t trigger : triggers) {
    REQUIRE(story.state().setTrigger(trigger, true));
  }
  for (const auto& [variable, value] : variables) {
    REQUIRE(story.state().setVariable(variable, value));
  }
  return story.play(section, 1);
}

} // namespace

TEST_CASE("the Toy Mansion's left guard fights when touched instead of talking for ever") {
  const std::string module = standIn(144, {7});
  const PatchPacks packs{"144.lua", module, "story/patches/toy_mansion_guard_144.lua"};
  const Played touched = play(packs, SectionRef{.script = 144, .section = 7});
  CHECK(touched.status == "ended");
  CHECK(ran(touched, "show_textbox(story_144.text.04b4)"));
  CHECK(ran(touched, "start_battle(0)"));
  CHECK(ran(touched, "trigger 298 = 1"));
  CHECK_FALSE(ran(touched, "trigger 1 = 1"));
}

TEST_CASE("the Back Dimension's second blue flame guard fights before it joins") {
  const std::string module = standIn(186, {8});
  const PatchPacks packs{"186.lua", module, "story/patches/back_dimension_blue_flame_186.lua"};
  const Played touched = play(packs, SectionRef{.script = 186, .section = 8});
  CHECK(touched.status == "ended");
  const auto battle = std::ranges::find(touched.events, std::string{"start_battle(0)"});
  const auto joined = std::ranges::find(touched.events, std::string{"trigger 304 = 1"});
  REQUIRE(battle != touched.events.end());
  REQUIRE(joined != touched.events.end());
  CHECK(battle < joined);
}

TEST_CASE("the attribute doors let any partner through once their guardian joined the city") {
  constexpr std::uint16_t Door = 0x33;
  const std::string sanctuary = standIn(88, {Door});
  const PatchPacks ice{"088.lua", sanctuary, "story/patches/attribute_door_088.lua"};
  const Played closed = play(ice, SectionRef{.script = 88, .section = Door});
  CHECK(ran(closed, "trigger 1 = 1"));
  const Played open = play(ice, SectionRef{.script = 88, .section = Door}, {220});
  CHECK(open.status == "ended");
  CHECK_FALSE(ran(open, "trigger 1 = 1"));
  // The back dimension's portal (variable 16) stays the original's.
  const Played portal = play(ice, SectionRef{.script = 88, .section = Door}, {220}, {{16, 1}});
  CHECK(ran(portal, "trigger 1 = 1"));

  const std::string gate = standIn(35, {Door});
  const PatchPacks mansion{"035.lua", gate, "story/patches/attribute_door_035.lua"};
  const Played shut = play(mansion, SectionRef{.script = 35, .section = Door});
  CHECK(ran(shut, "trigger 1 = 1"));
  const Played inside = play(mansion, SectionRef{.script = 35, .section = Door}, {266});
  CHECK_FALSE(ran(inside, "trigger 1 = 1"));
  CHECK(ran(inside, "warp_to(52,0,255)"));
}

TEST_CASE("the pond's dirt pile is taken away before the entry loads it once the digging is done") {
  constexpr std::uint16_t Entry = 0xFE;
  const std::string pond = standIn(29, {Entry});
  const PatchPacks packs{"029.lua", pond, "story/patches/dirt_pile_029.lua"};
  const std::string gone = std::format("call_routine({})", dwe::session::DirtPileGoneRoutine);
  const Played digging = play(packs, SectionRef{.script = 29, .section = Entry}, {}, {{18, 9}});
  CHECK(ran(digging, "trigger 1 = 1"));
  CHECK_FALSE(ran(digging, gone));
  const Played done = play(packs, SectionRef{.script = 29, .section = Entry}, {}, {{18, 10}});
  CHECK(ran(done, gone));
  CHECK(ran(done, "trigger 1 = 1"));
}
