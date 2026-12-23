#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

#include "story_lua_fixture.hpp"
#include "story_patch_fixture.hpp"

namespace {

using story_patch::PatchPacks;
using story_play::Played;
using story_play::SectionRef;
using story_play::StoryPlay;

constexpr std::uint16_t MachineScript = 9;
constexpr std::uint16_t MachineSection = 0x51;
constexpr std::int64_t BagMax = 99;

constexpr std::string_view MachineModule = R"lua(-- dwx lua 3: a module of the tests
local story <const> = story
local ENDED <const> = story.ENDED
return { script = 9, sections = {
  [0x51] = function()
    story.set_trigger(1)
    return ENDED
  end,
} }
)lua";

struct VendingVisit {
  std::int64_t money = 1000;
  std::int64_t meat = 0;
  bool bagFull = false;
  std::int64_t choice = 0;
};

struct Bag {
  std::int64_t money = 0;
  std::int64_t meat = 0;
  bool full = false;
  bool refused = false;
};

Played buyFromMachine(const PatchPacks& packs, const VendingVisit& visit, Bag& bag) {
  bag = {.money = visit.money, .meat = visit.meat, .full = visit.bagFull};
  StoryPlay play{packs.files()};
  story_patch::publishTalk(
      play, {"set_dialog_owner", "show_textbox", "call_routine", "entity_set_rotation"},
      visit.choice);
  REQUIRE(play.vm().api().publish(
      dwe::session::StoryNamespace, "money",
      [&bag](const dwe::script::ApiCall&) -> dwe::core::Result<dwe::script::ApiValue> {
        return dwe::script::ApiValue{bag.money};
      }));
  REQUIRE(play.vm().api().publish(
      dwe::session::StoryNamespace, "items",
      [&bag](const dwe::script::ApiCall&) -> dwe::core::Result<dwe::script::ApiValue> {
        return dwe::script::ApiValue{bag.meat};
      }));
  REQUIRE(play.vm().api().publish(
      dwe::session::StoryNamespace, "reduce_money",
      [&bag](const dwe::script::ApiCall& call) -> dwe::core::Result<dwe::script::ApiValue> {
        bag.money -= call.integer(0).value_or(0);
        return dwe::script::ApiValue{};
      }));
  REQUIRE(play.vm().api().publish(
      dwe::session::StoryNamespace, "give_item",
      [&bag, &play](const dwe::script::ApiCall&) -> dwe::core::Result<dwe::script::ApiValue> {
        bag.refused = bag.full || bag.meat >= BagMax;
        bag.meat += bag.refused ? 0 : 1;
        if (auto set = play.state().setTrigger(0, bag.refused); !set) {
          return std::unexpected{set.error()};
        }
        return dwe::script::ApiValue{};
      }));
  return play.play(SectionRef{.script = MachineScript, .section = MachineSection}, 1);
}

} // namespace

TEST_CASE("the vending machine takes bits only for what the bag takes") {
  const PatchPacks packs{"009.lua", MachineModule, "story/patches/vending_machine_009.lua"};
  Bag bag;

  const Played sold = buyFromMachine(packs, {.money = 1000, .meat = 5}, bag);
  CHECK(sold.status == "ended");
  CHECK(bag.meat == 6);
  CHECK(bag.money == 700);

  const Played capped = buyFromMachine(packs, {.money = 1000, .meat = BagMax}, bag);
  CHECK(capped.status == "ended");
  CHECK(bag.meat == BagMax);
  CHECK(bag.money == 1000);

  const Played full = buyFromMachine(packs, {.money = 1000, .meat = 3, .bagFull = true}, bag);
  CHECK(full.status == "ended");
  CHECK(bag.meat == 3);
  CHECK(bag.money == 1000);

  const Played poor = buyFromMachine(packs, {.money = 100, .meat = 0}, bag);
  CHECK(poor.status == "ended");
  CHECK(bag.meat == 0);
  CHECK(bag.money == 100);
}

TEST_CASE("a mod's rewrite of the vending machine takes the place of the game's") {
  constexpr std::string_view Rewrite = R"lua(
return { script = 9, rewrites = { [0x51] = function()
  story.reduce_money(50)
  return story.ENDED
end } }
)lua";
  const PatchPacks packs{"009.lua", MachineModule, "story/patches/vending_machine_009.lua",
                         Rewrite};
  Bag bag;
  const Played visit = buyFromMachine(packs, {.money = 1000, .meat = 5}, bag);
  CHECK(visit.status == "ended");
  CHECK(bag.meat == 5);
  CHECK(bag.money == 950);
}
