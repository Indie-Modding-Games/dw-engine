#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "story_lua_fixture.hpp"
#include "story_patch_fixture.hpp"

namespace {

using dwe::session::StoryImprovement;
using story_patch::PatchPacks;
using story_play::Played;
using story_play::ran;
using story_play::SectionRef;
using story_play::StoryPlay;

constexpr std::int64_t OperandVariable = 254;
constexpr auto CardMarket = static_cast<std::int64_t>(StoryImprovement::CardMarket);
// What the stand-in for the original's section does.
constexpr std::string_view OriginalRan = "trigger 1 = 1";

struct Keeper {
  std::string_view patch;
  SectionRef section;
  std::int64_t shop = 0;
  std::vector<std::int64_t> met;
  // The variable of the keeper of the day, and today's.
  std::int64_t dayVariable = 0;
  std::int64_t today = 0;
  // Whether the keeper asks before it shows the packs.
  bool asks = true;
};

std::vector<Keeper> keepers() {
  return {
      {.patch = "card_market_126",
       .section = {.script = 126, .section = 0x51},
       .met = {139},
       .asks = false},
      {.patch = "card_market_176",
       .section = {.script = 176, .section = 0x51},
       .shop = 1,
       .met = {233, 67},
       .dayVariable = 25,
       .today = 2},
      {.patch = "card_market_177",
       .section = {.script = 177, .section = 0x05},
       .shop = 2,
       .met = {252, 71},
       .dayVariable = 24,
       .today = 1},
      {.patch = "shop_job_049",
       .section = {.script = 49, .section = 0x51},
       .shop = 3,
       .met = {136}},
      {.patch = "card_market_128",
       .section = {.script = 128, .section = 0x05},
       .shop = 4,
       .met = {}},
      {.patch = "card_market_128",
       .section = {.script = 128, .section = 0x06},
       .shop = 4,
       .met = {}},
      {.patch = "card_market_139",
       .section = {.script = 139, .section = 0x51},
       .shop = 5,
       .met = {270},
       .asks = false},
      {.patch = "card_market_135",
       .section = {.script = 135, .section = 0x51},
       .shop = 6,
       .met = {122}},
  };
}

struct Visit {
  bool sellsPacks = true;
  bool met = true;
  std::int64_t choice = 1;
};

// The engine's answer to the patch's routines: the packs asked for with improvement 4, the shop
// opened, and the shop job in its original mode.
dwe::core::Result<dwe::script::ApiValue> answer(StoryPlay& play, bool sellsPacks,
                                                const dwe::script::ApiCall& call) {
  const auto routine = call.integer(0);
  const auto operand = play.state().variable(OperandVariable);
  if (!routine || !operand) {
    return dwe::core::fail("routine or operand unread");
  }
  if (*routine == dwe::session::CardMarketRoutine) {
    static_cast<void>(play.recorder().record(std::format("shop {}", *operand)));
  } else if (*routine == dwe::session::StoryImprovementRoutine) {
    const bool on = sellsPacks && *operand == CardMarket;
    if (auto set = play.state().setVariable(OperandVariable, on ? 1 : 0); !set) {
      return std::unexpected{set.error()};
    }
  }
  return dwe::script::ApiValue{};
}

Played visit(const Keeper& keeper, const Visit& visit) {
  const std::string module =
      std::format("-- dwx lua 3: a module of the tests\n"
                  "local story <const> = story\nlocal ENDED <const> = story.ENDED\n"
                  "return {{ script = {}, sections = {{\n  [{:#04x}] = function()\n"
                  "    story.set_trigger(1)\n    return ENDED\n  end,\n}} }}\n",
                  keeper.section.script, keeper.section.section);
  const std::string patch = std::format("story/patches/{}.lua", keeper.patch);
  const PatchPacks packs{std::format("{:03}.lua", keeper.section.script), module, patch};
  StoryPlay play{packs.files()};
  for (const std::int64_t trigger : keeper.met) {
    REQUIRE(play.state().setTrigger(trigger, visit.met));
  }
  REQUIRE(play.state().setVariable(keeper.dayVariable, keeper.today));
  story_patch::publishTalk(play, {"set_dialog_owner", "show_textbox", "entity_look_at_entity"},
                           visit.choice);
  REQUIRE(play.vm().api().publish(dwe::session::StoryNamespace,
                                  dwe::session::story_api::CallRoutine,
                                  [&play, &visit](const dwe::script::ApiCall& call) {
                                    return answer(play, visit.sellsPacks, call);
                                  }));
  return play.play(keeper.section, 1);
}

} // namespace

TEST_CASE("each keeper opens its own shop of packs, and the original's talk is a choice away") {
  for (const Keeper& keeper : keepers()) {
    CAPTURE(keeper.patch);
    CAPTURE(keeper.section.section);
    const std::string shop = std::format("shop {}", keeper.shop);

    const Played packs = visit(keeper, {.choice = 1});
    CHECK(packs.status == "ended");
    CHECK(ran(packs, shop));
    CHECK_FALSE(ran(packs, OriginalRan));

    for (const std::int64_t choice : {std::int64_t{0}, std::int64_t{2}, std::int64_t{-1}}) {
      CAPTURE(choice);
      const Played other = visit(keeper, {.choice = choice});
      CHECK(other.status == "ended");
      CHECK(ran(other, shop) == !keeper.asks);
      CHECK(ran(other, OriginalRan) == (keeper.asks && choice == 0));
    }
  }
}

TEST_CASE("without the packs, or before the keeper is met, the original's talk plays") {
  for (const Keeper& keeper : keepers()) {
    CAPTURE(keeper.patch);
    CAPTURE(keeper.section.section);
    const std::string shop = std::format("shop {}", keeper.shop);

    const Played off = visit(keeper, {.sellsPacks = false});
    CHECK(off.status == "ended");
    CHECK(ran(off, OriginalRan));
    CHECK_FALSE(ran(off, shop));
    if (!keeper.met.empty()) {
      const Played stranger = visit(keeper, {.met = false});
      CHECK(stranger.status == "ended");
      CHECK(ran(stranger, OriginalRan));
      CHECK_FALSE(ran(stranger, shop));
    }
  }
}
