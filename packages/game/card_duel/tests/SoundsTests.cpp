#include <CardSounds.hpp>

#include <doctest/doctest.h>

using namespace dwe::game::card_duel;

TEST_CASE("a card sound has a volume and files that take turns") {
  const auto sounds =
      parseCardSounds("sounds:\n- {name: draw, volume: 0.45, files: [duel/draw_1, duel/draw_2]}\n");
  REQUIRE(sounds);
  REQUIRE(sounds->size() == 1);
  CHECK(sounds->front().name == "draw");
  CHECK(sounds->front().volume == doctest::Approx(0.45));
  CHECK(sounds->front().files.back() == "duel/draw_2");
}

TEST_CASE("a card sound without files or louder than whole is an error") {
  CHECK_FALSE(parseCardSounds("sounds: [{name: draw, volume: 0.5, files: []}]"));
  CHECK_FALSE(parseCardSounds("sounds: [{name: draw, volume: 1.5, files: [duel/draw]}]"));
}
