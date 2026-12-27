#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "story_lua_fixture.hpp"
#include "story_patch_fixture.hpp"

namespace {

using story_patch::PatchPacks;
using story_play::Played;
using story_play::SectionRef;
using story_play::StoryPlay;

constexpr std::string_view LedgeSection = R"lua(-- dwx lua 3: a module of the tests
local story <const> = story
return { script = 43, sections = {
  [0x35] = function()
    story.set_trigger(1)
    return story.ENDED
  end,
} }
)lua";

constexpr std::string_view LandingSection = R"lua(-- dwx lua 3: a module of the tests
local story <const> = story
return { script = 42, sections = {
  [0x33] = function()
    story.set_trigger(1)
    return story.ENDED
  end,
} }
)lua";

struct LedgeVisit {
  SectionRef section;
  std::vector<std::int64_t> triggers;
  std::int64_t species = 3;
};

Played playLedge(const PatchPacks& packs, const LedgeVisit& visit) {
  StoryPlay story{packs.files()};
  for (const std::string_view call :
       {"set_dialog_owner", "show_textbox", "set_textbox_mode", "call_routine", "warp_to",
        "play_animation", "entity_set_rotation", "entity_look_at_entity", "entity_walk_to",
        "entity_walk_to_with_camera", "wait_for_entity"}) {
    REQUIRE(
        story.vm().api().publish(dwe::session::StoryNamespace, call,
                                 story_play::recordedCall(story.recorder(), std::string{call})));
  }
  REQUIRE(story.vm().api().publish(
      dwe::session::StoryNamespace, "store_partner_species",
      [&story, species = visit.species](
          const dwe::script::ApiCall& call) -> dwe::core::Result<dwe::script::ApiValue> {
        if (auto set = story.state().setVariable(call.integer(0).value_or(0), species); !set) {
          return std::unexpected{set.error()};
        }
        return dwe::script::ApiValue{};
      }));
  for (const std::int64_t trigger : visit.triggers) {
    REQUIRE(story.state().setTrigger(trigger, true));
  }
  return story.play(visit.section, 1);
}

std::ptrdiff_t ledgePlaceOf(const Played& played, std::string_view event) {
  return std::ranges::find(played.events, event) - played.events.begin();
}

} // namespace

TEST_CASE("the ledge of the canyon trembles, breaks and takes the two down on the second visit") {
  const PatchPacks packs{"043.lua", LedgeSection, "story/patches/ledge_fall_043.lua"};
  const SectionRef section{.script = 43, .section = 0x35};
  const Played second = playLedge(packs, {.section = section, .triggers = {141}});
  CHECK(second.failure == "");
  CHECK(std::ranges::count(second.events, "call_routine(270)") == 2);
  CHECK(ledgePlaceOf(second, "show_textbox(story_043.text.02c8)") <
        ledgePlaceOf(second, "call_routine(270)"));
  CHECK(story_play::ran(second, "show_textbox(story_043.text.0344)"));
  CHECK(story_play::ran(second, "warp_to(42,1,51)"));

  // The first visit, and one after the fall, are the original's.
  for (const std::vector<std::int64_t>& triggers :
       {std::vector<std::int64_t>{}, std::vector<std::int64_t>{141, 143}}) {
    const Played other = playLedge(packs, {.section = section, .triggers = triggers});
    CHECK(other.status == "ended");
    CHECK_FALSE(story_play::ran(other, "call_routine(270)"));
  }
}

TEST_CASE("the two land in the canyon before the original's section goes on") {
  const PatchPacks packs{"042.lua", LandingSection, "story/patches/ledge_fall_042.lua"};
  const SectionRef section{.script = 42, .section = 0x33};
  for (const std::int64_t species : {3, 6}) {
    const Played landed =
        playLedge(packs, {.section = section, .triggers = {}, .species = species});
    CHECK(landed.failure == "");
    CHECK(landed.status == "ended");
    CHECK(std::ranges::count(landed.events, "call_routine(270)") == 1);
    // A flyer does not fall: only the player lands.
    CHECK(story_play::ran(landed, species == 6 ? "var 254 = 4" : "var 254 = 3"));
  }
}
