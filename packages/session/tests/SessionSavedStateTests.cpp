#include <GameSession.hpp>
#include <SaveFile.hpp>
#include <SessionSlotNames.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <ostream>
#include <vector>

#include "SessionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::save::SaveFile;
using dwe::session::GameSession;
using dwe::session::summaryFromSections;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGame;
using dwe::session::testing::TestPacks;
using dwe::session::testing::session_rig::throughText;

TEST_CASE("a finished game saves where it continues and loads finished until a story save") {
  // main_menu.c: gameClearSave sets MAIN_STATE 2 and CURRENT_SCREEN getFileCityTopMap, keeping the
  // player's position; writeSavegame and loadSavegame keep MAIN_STATE; openSaveMachine sets 1.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  SaveFile placed = session->saves().saveFile().value();
  dwe::core::YamlNode field = dwe::core::YamlNode::mapping();
  field.set("map", dwe::core::YamlNode::scalar("tend"));
  dwe::core::YamlNode position = dwe::core::YamlNode::sequence();
  for (const char* axis : {"1", "2", "3"}) {
    position.append(dwe::core::YamlNode::scalar(axis));
  }
  field.set("position", position);
  field.set("yaw", dwe::core::YamlNode::scalar("0.5"));
  placed.sections.at("field").state = field;
  REQUIRE(session->saves().loadFile(throughText(placed)));
  CHECK_FALSE(session->progress().gameCleared());

  session->progress().markGameCleared("fila");
  const SaveFile finished = throughText(session->saves().saveFile().value());
  CHECK(finished.header.summary.map == "fila");
  const auto loaded = newGame(packs, nullptr, 99);
  REQUIRE(loaded->saves().loadFile(finished));
  CHECK(loaded->progress().gameCleared());
  REQUIRE(loaded->field().savedPlace().has_value());
  CHECK(loaded->field().savedPlace()->map == "fila");
  CHECK(loaded->field().savedPlace()->spawn.position.z == doctest::Approx(3.0F));
  CHECK(loaded->field().savedPlace()->spawn.yaw == doctest::Approx(0.5F));

  // A finished game saved again stays finished; once the story plays on it saves as one.
  REQUIRE(loaded->saves().loadFile(throughText(loaded->saves().saveFile().value())));
  CHECK(loaded->progress().gameCleared());
  loaded->progress().resumeStory();
  REQUIRE(loaded->saves().loadFile(throughText(loaded->saves().saveFile().value())));
  CHECK_FALSE(loaded->progress().gameCleared());
  // A new game is never finished, and a game saved off the field keeps the mark.
  session->progress().markGameCleared(std::nullopt);
  REQUIRE(session->startNewGame());
  CHECK_FALSE(session->progress().gameCleared());
  session->progress().markGameCleared(std::nullopt);
  SaveFile placeless = session->saves().saveFile().value();
  CHECK(placeless.sections.at("field").state.find("map") == nullptr);
  REQUIRE(loaded->saves().loadFile(throughText(placeless)));
  CHECK(loaded->progress().gameCleared());
  CHECK_FALSE(loaded->field().savedPlace().has_value());
}

TEST_CASE("a game saved on the field loads with the player's and the partner's places") {
  // main_menu.c: writeSavegame keeps the player's and the partner's positions; loadSavegame and
  // initializeLoadedMap put both back.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  SaveFile placed = session->saves().saveFile().value();
  const auto axes = [](const char* x, const char* y, const char* z) {
    dwe::core::YamlNode position = dwe::core::YamlNode::sequence();
    for (const char* axis : {x, y, z}) {
      position.append(dwe::core::YamlNode::scalar(axis));
    }
    return position;
  };
  dwe::core::YamlNode playerOnly = dwe::core::YamlNode::mapping();
  playerOnly.set("map", dwe::core::YamlNode::scalar("room08"));
  playerOnly.set("position", axes("-300", "0", "790"));
  playerOnly.set("yaw", dwe::core::YamlNode::scalar("1.5"));
  dwe::core::YamlNode field = playerOnly;
  field.set("partner_position", axes("-196", "0", "1029"));
  field.set("partner_yaw", dwe::core::YamlNode::scalar("-0.25"));
  // The map's NPCs a battle took off before the save (slots), kept off when the game loads there.
  dwe::core::YamlNode gone = dwe::core::YamlNode::sequence();
  for (const char* slot : {"2", "5"}) {
    gone.append(dwe::core::YamlNode::scalar(slot));
  }
  field.set("gone_npcs", gone);
  placed.sections.at("field").state = field;
  REQUIRE(session->saves().loadFile(throughText(placed)));

  // Saved again, both places come back as they were.
  const auto loaded = newGame(packs, nullptr, 11);
  REQUIRE(loaded->saves().loadFile(throughText(session->saves().saveFile().value())));
  const auto& place = loaded->field().savedPlace();
  REQUIRE(place.has_value());
  CHECK(place->map == "room08");
  CHECK(place->spawn.position.x == doctest::Approx(-300.0F));
  CHECK(place->spawn.position.z == doctest::Approx(790.0F));
  CHECK(place->spawn.yaw == doctest::Approx(1.5F));
  REQUIRE(place->partner.has_value());
  CHECK(place->partner->position.x == doctest::Approx(-196.0F));
  CHECK(place->partner->position.z == doctest::Approx(1029.0F));
  CHECK(place->partner->yaw == doctest::Approx(-0.25F));
  CHECK(place->goneNpcs == std::vector<std::size_t>{2, 5});

  // A save from before the partner's place was kept loads without one: the field puts the partner
  // next to the player.
  placed.sections.at("field").state = playerOnly;
  REQUIRE(loaded->saves().loadFile(throughText(placed)));
  REQUIRE(loaded->field().savedPlace().has_value());
  CHECK_FALSE(loaded->field().savedPlace()->partner.has_value());
  CHECK(loaded->field().savedPlace()->goneNpcs.empty());
  const SaveFile resaved = loaded->saves().saveFile().value();
  CHECK(resaved.sections.at("field").state.find("partner_position") == nullptr);
  CHECK(resaved.sections.at("field").state.find("gone_npcs") == nullptr);
}

TEST_CASE(
    "a game saves the mode it plays; a save from before the modes or the variants plays Folder "
    "Mode") {
  const TestPacks packs;
  auto created = GameSession::create({.files = &packs.files(),
                                      .rulesetId = "original",
                                      .rules = std::nullopt,
                                      .modeId = "arena",
                                      .species = dwe::session::testing::madeUpTable(),
                                      .seed = 7,
                                      .storage = nullptr,
                                      .gameVersion = "test",
                                      .wallClock = [] { return dwe::session::testing::SaveDate; },
                                      .systems = {}});
  REQUIRE_MESSAGE(created.has_value(), errorOf(created));
  GameSession& session = **created;
  REQUIRE(session.startNewGame());
  CHECK(session.rules().mode() == "arena");
  CHECK(session.saves().saveFile().value().header.summary.mode == "arena");

  SaveFile file = throughText(session.saves().saveFile().value());
  REQUIRE(file.sections.contains("mode"));
  const auto loaded = newGame(packs, nullptr, 99);
  CHECK(loaded->rules().mode() == "folder");
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().mode() == "arena");

  file.sections.at("mode").state.set("id", dwe::core::YamlNode::scalar("original"));
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().mode() == "folder");
  CHECK(summaryFromSections(file).mode == "folder");

  file.sections.erase("mode");
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().mode() == "folder");
}

TEST_CASE("a game saves its battle system with the mode; a save without one plays Classic") {
  const TestPacks packs;
  auto created = GameSession::create({.files = &packs.files(),
                                      .rulesetId = "original",
                                      .rules = std::nullopt,
                                      .modeId = "folder",
                                      .battle = "folder",
                                      .species = dwe::session::testing::madeUpTable(),
                                      .seed = 7,
                                      .storage = nullptr,
                                      .gameVersion = "test",
                                      .wallClock = [] { return dwe::session::testing::SaveDate; },
                                      .systems = {}});
  REQUIRE_MESSAGE(created.has_value(), errorOf(created));
  GameSession& session = **created;
  REQUIRE(session.startNewGame());
  CHECK(session.rules().battleSystem() == "folder");

  SaveFile file = throughText(session.saves().saveFile().value());
  const auto loaded = newGame(packs, nullptr, 99);
  CHECK(loaded->rules().battleSystem() == "classic");
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().battleSystem() == "folder");
  REQUIRE(loaded->rules().setBattleSystem("classic"));
  CHECK(loaded->rules().battleSystem() == "classic");
  CHECK_FALSE(loaded->rules().setBattleSystem("turns"));

  file.sections.at("mode").state.set("battle", dwe::core::YamlNode::scalar("turns"));
  CHECK_FALSE(loaded->saves().loadFile(file));
  file.sections.at("mode").state = dwe::core::YamlNode::mapping();
  file.sections.at("mode").state.set("id", dwe::core::YamlNode::scalar("folder"));
  REQUIRE(loaded->saves().loadFile(file));
  CHECK(loaded->rules().battleSystem() == "classic");
}
