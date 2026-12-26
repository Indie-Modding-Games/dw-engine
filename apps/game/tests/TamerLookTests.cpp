#include <doctest/doctest.h>

#include <string>

#include "GamePackUi.hpp"
#include "tamer_look/NewGameLook.hpp"
#include "tamer_look/TamerLookController.hpp"

using dwe::app::parseTamerLooks;
using dwe::app::steppedLook;
using dwe::session::TamerLook;

TEST_CASE("the look page steps a slot through its parts and back to the base tamer's") {
  const auto book = parseTamerLooks("parts:\n"
                                    "  - {id: red, slot: shirt, name: test.red}\n"
                                    "  - {id: cap, slot: hairstyle, name: test.cap}\n"
                                    "  - {id: blue, slot: shirt, name: test.blue}\n");
  REQUIRE(book.has_value());
  TamerLook look = steppedLook(*book, {}, "shirt", 1);
  CHECK(look.at("shirt") == "red");
  look = steppedLook(*book, look, "shirt", 1);
  CHECK(look.at("shirt") == "blue");
  look = steppedLook(*book, look, "shirt", 1);
  CHECK_FALSE(look.contains("shirt"));
  look = steppedLook(*book, look, "shirt", -1);
  CHECK(look.at("shirt") == "blue");
  look = steppedLook(*book, {{"hairstyle", "cap"}}, "hairstyle", -1);
  CHECK(look.empty());
  CHECK(steppedLook(*book, {}, "shoes", 1).empty());
}

TEST_CASE("the look page of a new game takes the keys while it is open") {
  const dwe::app::test::GamePackUi game{
      "en",
      [](dwe::assets::MemoryFileSystem& memory) {
        memory.addFile("packs/tests/pack.yaml",
                       "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
        memory.addFile("packs/tests/data/tamer_looks.yaml",
                       "parts:\n  - {id: red, slot: shirt, name: test.red}\n");
      },
      "packs/tests"};
  game.load("tamer_look", "ui/tamer_look/document");
  dwe::app::NewGameLook look{*game.ui, *game.files};
  CHECK_FALSE(game.ui->hasModal());
  CHECK(look.waiting());
  CHECK(game.ui->hasModal());
}
