#include <CardMarket.hpp>
#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "story_lua_fixture.hpp"
#include "story_patch_fixture.hpp"

namespace {

using dwe::session::CollectorOffer;
using story_play::Played;
using story_play::ran;
using story_play::SectionRef;
using story_play::StoryPlay;

constexpr auto CardMarket = static_cast<std::int64_t>(dwe::session::StoryImprovement::CardMarket);
constexpr std::int64_t BagFullTrigger = 0;
constexpr std::int64_t MetTrigger = 362;
constexpr std::string_view OriginalRan = "trigger 1 = 1";
constexpr std::string_view Which = "card_market.story.collector.which";
constexpr std::string_view WhichMenu = "card_market.story.collector.which_menu";
constexpr std::string_view Needed = "card_market.story.collector.needed";
constexpr std::string_view Later = "card_market.story.collector.later";

struct Collector {
  SectionRef section;
  // What the collector adds to its own lines.
  std::string_view line;
  // The menu of the original's answer, yes first.
  std::string_view menu;
  std::vector<std::int64_t> usualCards;
};

const std::vector<Collector>& collectors() {
  static const std::vector<Collector> all{
      {.section = {.script = 121, .section = 0x05},
       .line = "card_market.story.collector.duel_too",
       .menu = "story_121.text.012a",
       .usualCards = {30}},
      {.section = {.script = 138, .section = 0x05},
       .line = "card_market.story.collector.duel_too",
       .menu = "story_138.text.0108",
       .usualCards = {19, 24, 57}},
      {.section = {.script = 159, .section = 0x06},
       .line = "card_market.story.collector.no_king",
       .menu = "story_159.text.0986",
       .usualCards = {21}},
  };
  return all;
}

struct Visit {
  CollectorOffer offer = CollectorOffer::Nothing;
  bool usual = false;
  bool sellsPacks = true;
  bool met = true;
  bool bagFull = false;
  std::int64_t which = 0;
  std::int64_t agrees = 0;
};

std::string said(std::string_view key) {
  return std::format("show_textbox({})", key);
}
std::string asked(std::string_view menu) {
  return std::format("menu {}", menu);
}
std::string tookDuelCards(const Collector& collector) {
  return std::format("trade {}", collector.section.script);
}
bool talked(const Played& played) {
  return std::ranges::any_of(played.events, [](const std::string& event) {
    return event.starts_with("show_textbox") || event.starts_with("menu");
  });
}

dwe::core::Result<dwe::script::ApiValue>
answer(StoryPlay& play, const Visit& visit, std::int64_t script, const dwe::script::ApiCall& call) {
  const auto routine = story_patch::routineCall(play, call);
  if (!routine) {
    return std::unexpected{routine.error()};
  }
  switch (routine->routine) {
  case dwe::session::StoryImprovementRoutine:
    return story_patch::answered(play, visit.sellsPacks && routine->operand == CardMarket ? 1 : 0);
  case dwe::session::CollectorOfferRoutine:
    CHECK(routine->operand == script);
    return story_patch::answered(play, static_cast<std::int64_t>(visit.offer));
  case dwe::session::CollectorTradeRoutine:
    static_cast<void>(play.recorder().record(std::format("trade {}", routine->operand)));
    return story_patch::answered(play, 1);
  default:
    return dwe::script::ApiValue{};
  }
}

// The section over a stand-in of the original's, which only leaves its mark.
Played visit(const Collector& collector, const Visit& visit) {
  const std::string module =
      std::format("-- dwx lua 3: a module of the tests\n"
                  "local story <const> = story\nlocal ENDED <const> = story.ENDED\n"
                  "return {{ script = {}, sections = {{\n  [{:#04x}] = function()\n"
                  "    story.set_trigger(1)\n    return ENDED\n  end,\n}} }}\n",
                  collector.section.script, collector.section.section);
  const std::string patch =
      std::format("story/patches/card_market_{}.lua", collector.section.script);
  const story_patch::PatchPacks packs{
      std::format("{:03}.lua", collector.section.script), module,
      std::vector<std::string_view>{patch, "story/patches/card_collectors.lua"}};
  StoryPlay play{packs.files()};
  REQUIRE(play.state().setTrigger(MetTrigger, visit.met));
  REQUIRE(play.state().setTrigger(BagFullTrigger, visit.bagFull));
  const auto publish = [&play](std::string_view name, dwe::script::ApiFunction function) {
    REQUIRE(play.vm().api().publish(dwe::session::StoryNamespace, name, std::move(function)));
  };
  for (const std::string_view call : {"set_dialog_owner", "show_textbox", "give_item"}) {
    publish(call, story_play::recordedCall(play.recorder(), std::string{call}));
  }
  publish(
      "cards", [&](const dwe::script::ApiCall& call) -> dwe::core::Result<dwe::script::ApiValue> {
        const auto card = call.integer(0);
        const bool has = visit.usual && card && std::ranges::contains(collector.usualCards, *card);
        return dwe::script::ApiValue{std::int64_t{has ? 1 : 0}};
      });
  publish("set_selection",
          [&](const dwe::script::ApiCall& call) -> dwe::core::Result<dwe::script::ApiValue> {
            const auto menu = call.text(0);
            if (!menu) {
              return std::unexpected{menu.error()};
            }
            static_cast<void>(play.recorder().record(asked(*menu)));
            return dwe::script::ApiValue{*menu == WhichMenu ? visit.which : visit.agrees};
          });
  publish(dwe::session::story_api::CallRoutine, [&](const dwe::script::ApiCall& call) {
    return answer(play, visit, collector.section.script, call);
  });
  Played played = play.play(collector.section, 1);
  CHECK_MESSAGE(played.status == "ended", played.failure);
  return played;
}

} // namespace

TEST_CASE("with no packs on sale a collector is the original's, whatever the player has") {
  for (const Collector& collector : collectors()) {
    CAPTURE(collector.section.script);
    for (const bool usual : {false, true}) {
      const Played off =
          visit(collector, {.offer = CollectorOffer::Ready, .usual = usual, .sellsPacks = false});
      CHECK(ran(off, OriginalRan));
      CHECK_FALSE(talked(off));
      CHECK_FALSE(ran(off, tookDuelCards(collector)));
    }
  }
}

TEST_CASE("with only the original's cards a collector is the original's") {
  for (const Collector& collector : collectors()) {
    CAPTURE(collector.section.script);
    for (const auto offer : {CollectorOffer::Nothing, CollectorOffer::Needed, CollectorOffer::Later,
                             CollectorOffer::Full}) {
      const Played usual = visit(collector, {.offer = offer, .usual = true});
      CHECK(ran(usual, OriginalRan));
      CHECK_FALSE(talked(usual));
    }
  }
}

TEST_CASE("with neither kind, or no duel card to spare, the collector says so after its own talk") {
  for (const Collector& collector : collectors()) {
    CAPTURE(collector.section.script);
    for (const auto& [offer, line] :
         {std::pair{CollectorOffer::Nothing, collector.line},
          std::pair{CollectorOffer::Needed, Needed}, std::pair{CollectorOffer::Later, Later}}) {
      CAPTURE(line);
      const Played none = visit(collector, {.offer = offer});
      CHECK(ran(none, OriginalRan));
      CHECK(none.events.back() == said(line));
      CHECK_FALSE(ran(none, tookDuelCards(collector)));
    }
  }
  const Played full = visit(collectors().back(), {.offer = CollectorOffer::Full});
  CHECK(full.events.back() == said("story_159.text.1610"));
}

TEST_CASE("with a duel card to spare the collector takes it when the player agrees") {
  for (const Collector& collector : collectors()) {
    CAPTURE(collector.section.script);
    const Played yes = visit(collector, {.offer = CollectorOffer::Ready});
    CHECK(ran(yes, said(collector.line)));
    CHECK(ran(yes, asked(collector.menu)));
    CHECK(ran(yes, tookDuelCards(collector)));
    CHECK_FALSE(ran(yes, asked(WhichMenu)));
    CHECK_FALSE(ran(yes, OriginalRan));
    for (const std::int64_t no : {std::int64_t{1}, std::int64_t{-1}}) {
      const Played refused = visit(collector, {.offer = CollectorOffer::Ready, .agrees = no});
      CHECK(ran(refused, asked(collector.menu)));
      CHECK_FALSE(ran(refused, tookDuelCards(collector)));
      CHECK_FALSE(ran(refused, OriginalRan));
    }
  }
}

TEST_CASE("with both kinds the collector asks which") {
  for (const Collector& collector : collectors()) {
    CAPTURE(collector.section.script);
    Visit both{.offer = CollectorOffer::Ready, .usual = true};
    const Played usual = visit(collector, both);
    CHECK(ran(usual, said(Which)));
    CHECK(ran(usual, OriginalRan));
    CHECK_FALSE(ran(usual, tookDuelCards(collector)));
    both.which = 1;
    const Played duel = visit(collector, both);
    CHECK(ran(duel, tookDuelCards(collector)));
    CHECK_FALSE(ran(duel, OriginalRan));
    for (const std::int64_t neither : {std::int64_t{2}, std::int64_t{-1}}) {
      both.which = neither;
      const Played left = visit(collector, both);
      CHECK_FALSE(ran(left, tookDuelCards(collector)));
      CHECK_FALSE(ran(left, OriginalRan));
      CHECK_FALSE(ran(left, asked(collector.menu)));
    }
  }
}

TEST_CASE("the collector of three cards gives its item, and keeps no card when the bag is full") {
  const Collector& trio = collectors().at(1);
  const Played given = visit(trio, {.offer = CollectorOffer::Ready});
  CHECK(ran(given, "give_item(107,1)"));
  CHECK(ran(given, tookDuelCards(trio)));
  const Played full = visit(trio, {.offer = CollectorOffer::Ready, .bagFull = true});
  CHECK(full.events.back() == said("story_138.text.01b4"));
  CHECK_FALSE(ran(full, tookDuelCards(trio)));
}

TEST_CASE("the collector who swaps has other things to say until the player has met it") {
  const Played stranger =
      visit(collectors().back(), {.offer = CollectorOffer::Ready, .usual = true, .met = false});
  CHECK(ran(stranger, OriginalRan));
  CHECK_FALSE(talked(stranger));
}
