#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <tuple>

#include "story_lua_fixture.hpp"
#include "story_patch_fixture.hpp"

namespace {

using dwe::session::StoryImprovement;
using story_patch::PatchPacks;
using story_play::Played;
using story_play::SectionRef;
using story_play::StoryPlay;

constexpr std::int64_t Operand = 254;
constexpr auto BulkTrades = static_cast<std::int64_t>(StoryImprovement::BulkTrades);
constexpr std::uint16_t FarmScript = 207;
constexpr std::uint16_t FarmSection = 0x0B;
constexpr std::int64_t DaysSinceMeat = 31;
constexpr std::int64_t Vegiemon = 225;
constexpr std::int64_t VegiemonMet = 186;
constexpr std::int64_t Palmon = 246;
constexpr std::int64_t PalmonMet = 82;

// A stand-in for story/207.lua: the farm's section sets trigger 1, so the tests tell it ran.
constexpr std::string_view FarmModule = R"lua(-- dwx lua 3: a module of the tests
local story <const> = story
local ENDED <const> = story.ENDED
return { script = 207, sections = {
  [0x0b] = function()
    story.set_trigger(1)
    return ENDED
  end,
} }
)lua";

struct Farm {
  bool on = true;
  std::int64_t days = 0;
  std::int64_t farmer = Vegiemon;
};

// Talks to the farmer, the engine answering routine 261 with `on` for the bulk trades and recording
// the stall routine 264 opens; the player always picks "Buy".
Played talkToFarmer(const PatchPacks& packs, const Farm& farm) {
  StoryPlay play{packs.files()};
  REQUIRE(play.state().setVariable(DaysSinceMeat, farm.days));
  REQUIRE(play.state().setTrigger(farm.farmer, true));
  REQUIRE(play.state().setTrigger(VegiemonMet, true));
  REQUIRE(play.state().setTrigger(PalmonMet, true));
  for (const std::string_view talk : {"set_dialog_owner", "show_textbox"}) {
    REQUIRE(play.vm().api().publish(dwe::session::StoryNamespace, talk,
                                    story_play::recordedCall(play.recorder(), std::string{talk})));
  }
  REQUIRE(play.vm().api().publish(
      dwe::session::StoryNamespace, "set_selection",
      story_play::recordedCall(play.recorder(), "set_selection", std::int64_t{0})));
  REQUIRE(play.vm().api().publish(
      dwe::session::StoryNamespace, dwe::session::story_api::CallRoutine,
      [&play, farm](const dwe::script::ApiCall& call) -> dwe::core::Result<dwe::script::ApiValue> {
        const auto routine = call.integer(0);
        const auto asked = play.state().variable(Operand);
        if (!routine || !asked) {
          return dwe::core::fail("routine or operand unread");
        }
        if (*routine == dwe::session::StallRoutine) {
          static_cast<void>(play.recorder().record(std::format("stall {}", *asked)));
          return dwe::script::ApiValue{};
        }
        const bool yes =
            *routine == dwe::session::StoryImprovementRoutine && *asked == BulkTrades && farm.on;
        if (auto written = play.state().setVariable(Operand, yes ? 1 : 0); !written) {
          return std::unexpected{written.error()};
        }
        return dwe::script::ApiValue{};
      }));
  return play.play(SectionRef{.script = FarmScript, .section = FarmSection}, 1);
}

bool ran(const Played& played, std::string_view event) {
  return std::ranges::contains(played.events, std::string{event});
}

} // namespace

TEST_CASE("the meat farm patch sells at a stall once today's meat is given") {
  const PatchPacks packs{"207.lua", FarmModule, "story/patches/meat_farm_207.lua"};

  // Vegiemon's vegetables are stall 1 and Palmon's Giant Meat stall 0.
  for (const auto& [farmer, stall] :
       {std::tuple{Vegiemon, "stall 1"}, std::tuple{Palmon, "stall 0"}}) {
    CAPTURE(farmer);
    const Played sold = talkToFarmer(packs, {.on = true, .days = 0, .farmer = farmer});
    CHECK(sold.status == "ended");
    CHECK(ran(sold, stall));
    CHECK_FALSE(ran(sold, "trigger 1 = 1"));
  }

  // The original's section with the option off, with a harvest waiting or at Tanemon's farm.
  // Tanemon's farm: neither Vegiemon nor Palmon, only the farm visited (74).
  constexpr std::int64_t Tanemon = 74;
  for (const auto& [on, days, farmer] :
       {std::tuple{false, std::int64_t{0}, Vegiemon}, std::tuple{true, std::int64_t{1}, Palmon},
        std::tuple{true, std::int64_t{0}, Tanemon}}) {
    CAPTURE(on);
    CAPTURE(days);
    const Played original = talkToFarmer(packs, {.on = on, .days = days, .farmer = farmer});
    CHECK(original.status == "ended");
    CHECK(ran(original, "trigger 1 = 1"));
    CHECK_FALSE(ran(original, "stall 0"));
    CHECK_FALSE(ran(original, "stall 1"));
  }
}
