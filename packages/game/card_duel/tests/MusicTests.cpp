#include <CardDuelMusic.hpp>

#include <doctest/doctest.h>

using namespace dwe::game::card_duel;

TEST_CASE("a table plays its theme's track, and the default one without a track of its own") {
  const auto music = parseDuelMusic("default: wood\n"
                                    "won: duel/music/won\n"
                                    "tracks:\n"
                                    "- {name: wood, calm: duel/music/wood}\n"
                                    "- {name: forge, calm: duel/music/forge, tense: "
                                    "duel/music/forge_tense, themes: [lava, desert]}\n");
  REQUIRE(music);
  CHECK(music->trackFor("lava").calm == "duel/music/forge");
  CHECK(music->trackFor("desert").tense == "duel/music/forge_tense");
  CHECK(music->trackFor("sky").calm == "duel/music/wood");
  CHECK(music->trackFor("").tense.empty());
  CHECK(music->won == "duel/music/won");
  CHECK(music->lost.empty());
}

TEST_CASE("duel music whose default is no track of it is an error; without a file it is silent") {
  CHECK_FALSE(parseDuelMusic("default: snow\ntracks: [{name: wood, calm: duel/music/wood}]\n"));
  CHECK(DuelMusic{}.trackFor("lava").calm.empty());
}
