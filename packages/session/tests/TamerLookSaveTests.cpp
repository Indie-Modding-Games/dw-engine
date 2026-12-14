#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <SaveFile.hpp>
#include <SessionProgress.hpp>
#include <SessionRecords.hpp>
#include <SessionSaveSections.hpp>

#include <doctest/doctest.h>

#include <string>
#include <utility>

#include "PackStoryRig.hpp"

using dwe::session::TamerLook;
using dwe::session::testing::loadedRig;
using dwe::session::testing::packStoryDigimon;
using dwe::session::testing::packStoryRig;
using dwe::session::testing::savedFile;
using dwe::session::testing::TestPacks;

TEST_CASE("the tamer's look starts with the new game's choice and goes in the save") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  auto game = packStoryRig(packs);
  CHECK(game.session->progress().tamer().look.empty());

  const TamerLook look{{"shirt", "test_red_shirt"}, {"backpack", "test_no_pack"}};
  REQUIRE(
      game.session->startNewGame({.partner = "", .tamerName = "", .partnerName = "", .look = look})
          .has_value());
  CHECK(game.session->progress().tamer().look == look);

  const auto file = savedFile(game);
  CHECK(loadedRig(packs, file).session->progress().tamer().look == look);

  game.session->progress().setTamerLook({});
  CHECK(loadedRig(packs, savedFile(game)).session->progress().tamer().look.empty());
}

TEST_CASE("a save from before looks loads with the base tamer") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  auto game = packStoryRig(packs);
  game.session->progress().setTamerLook({{"shirt", "test_red_shirt"}});
  auto file = savedFile(game);
  auto& tamer = file.sections.at(std::string{dwe::session::sections::TamerName}).state;
  auto text = dwe::core::emitYaml(tamer);
  REQUIRE(text.has_value());
  const std::size_t look = text->find("look:");
  REQUIRE(look != std::string::npos);
  text->erase(look);
  auto older = dwe::core::parseYaml(*text);
  REQUIRE(older.has_value());
  tamer = std::move(*older);
  const auto loaded = loadedRig(packs, file);
  CHECK(loaded.session->progress().tamer().look.empty());
  CHECK(loaded.session->progress().tamer().level == game.session->progress().tamer().level);
}
