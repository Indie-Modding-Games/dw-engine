#include <CityAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerState.hpp>
#include <StoryAdapter.hpp>
#include <StoryPackState.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>

#include "PackStoryRig.hpp"

using dwe::session::StoryPackState;
using dwe::session::testing::loadedRig;
using dwe::session::testing::packStoryDigimon;
using dwe::session::testing::packStoryRig;
using dwe::session::testing::PackStoryRig;
using dwe::session::testing::runPackStory;
using dwe::session::testing::savedFile;
using dwe::session::testing::TestPacks;

TEST_CASE("wide registers and recruits by id are saved, the scratch registers are not") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  runPackStory(game, "story.set_wreg(0, 70000)\nstory.set_wreg(15, -3)\nstory.set_wreg(40, 9)\n"
                     "assert(story.wreg(0) == 70000 and story.wreg(40) == 9)\n"
                     "assert(not pcall(story.set_wreg, 64, 1))\n"
                     "story.set_recruited('more:pebble')\n"
                     "assert(story.recruited('more:pebble'))\n"
                     "assert(not story.recruited('more:stone'))");

  // A species in the city rules' range joins by its recruit trigger, as the original's scripts do.
  runPackStory(game, "story.set_recruited('nume')");
  CHECK(game.story->state().trigger(200 + 11).value());
  CHECK_FALSE(game.packState->recruited("nume"));

  auto file = savedFile(game);
  const PackStoryRig loaded = loadedRig(packs, file);
  runPackStory(loaded, "assert(story.wreg(0) == 70000 and story.wreg(15) == -3)\n"
                       "assert(story.wreg(40) == 0)\n"
                       "assert(story.recruited('more:pebble') and story.recruited('nume'))\n"
                       "story.set_recruited('more:pebble', false)\n"
                       "assert(not story.recruited('more:pebble'))");

  file.sections.erase(std::string{StoryPackState::SaveName});
  REQUIRE(loaded.session->saves().loadFile(file));
  CHECK(loaded.packState->recruits().empty());
  CHECK(loaded.packState->wide(0).value() == 0);
}

TEST_CASE("the extended dialect's register orders change the wide registers") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  const std::string partner = game.session->partner().state().species;
  runPackStory(game, std::format("story.set_wreg(1, 40)\nstory.add_to_wreg(1, 5)\n"
                                 "story.reduce_wreg(1, 15)\nstory.copy_wreg(1, 2)\n"
                                 "assert(story.wreg(1) == 30 and story.wreg(2) == 30)\n"
                                 "assert(not pcall(story.copy_wreg, 1, 64))\n"
                                 "assert(story.partner_species() == '{}')\n"
                                 "story.set_wreg(3, 12345)\nstory.store_partner_species_wide(3)",
                                 partner));
  CHECK(game.packState->wide(3).value() != 12345);
}

TEST_CASE("a roster city counts the recruited residents' points by species id") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  REQUIRE(game.session->rules()
              .store()
              .setValue("city", "prosperity",
                        "{mode: roster, points_variable: 1, residents: [{species: champ, points: "
                        "5}, {species: 'more:pebble', points: 300}]}")
              .has_value());
  game.session->tick(0.0);
  CHECK(game.city->prosperity() == 0);

  REQUIRE(game.city->setRecruited("champ", true).has_value());
  CHECK(game.city->prosperity() == 5);
  // In a roster even the original's species join by id, not by their trigger.
  CHECK_FALSE(game.story->state().trigger(200 + 5).value());
  REQUIRE(game.city->setRecruited("more:pebble", true).has_value());
  CHECK(game.city->prosperity() == 255);

  const auto residents = game.city->residents();
  REQUIRE(residents.size() == 2);
  CHECK(residents[0].species == 5);
  CHECK(residents[0].id == "champ");
  CHECK(residents[1].recruited);
  CHECK(residents[1].id == "more:pebble");

  CHECK_FALSE(game.session->rules()
                  .store()
                  .setValue("city", "prosperity", "{mode: roster, points_variable: 1}")
                  .has_value());
}

TEST_CASE("a pack's residents add to the points of the original's range") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const PackStoryRig game = packStoryRig(packs);
  REQUIRE(game.city->setRecruited("nume", true).has_value());
  game.city->recalculate();
  const std::int32_t original = game.city->prosperity().value();
  const std::size_t originalResidents = game.city->residents().size();
  REQUIRE(original > 0);

  REQUIRE(game.session->rules()
              .store()
              .setValue("city", "prosperity",
                        "{points_variable: 1, recruit_trigger: 200, first_species: 3, end_species: "
                        "59, min_level: 3, level_offset: 2, one_point_species: [11, 39, 53], "
                        "cup_variable: 3, no_cup_from: 23, registration_triggers: [37, 38, 39], "
                        "residents: [{species: 'more:pebble', points: 3}]}")
              .has_value());
  game.session->tick(0.0);
  game.city->recalculate();
  CHECK(game.city->prosperity() == original);

  REQUIRE(game.city->setRecruited("more:pebble", true).has_value());
  game.city->recalculate();
  game.city->recalculate();
  CHECK(game.city->prosperity() == original + 3);
  // The original's species keep joining by their trigger.
  CHECK(game.story->state().trigger(200 + 11).value());

  const auto residents = game.city->residents();
  REQUIRE(residents.size() == originalResidents + 1);
  CHECK(residents.back().id == "more:pebble");
  CHECK(residents.back().recruited);
}
