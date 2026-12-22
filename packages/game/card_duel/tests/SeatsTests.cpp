#include <CardDuelSeats.hpp>

#include <doctest/doctest.h>

using namespace dwe::game::card_duel;

TEST_CASE("a rival's deck picks its theme, card back and portrait; the rest is the rival's") {
  const auto seats = parseDuelSeats("player: {back: book, portrait: one}\n"
                                    "rival: {theme: city, back: snowflake}\n"
                                    "decks:\n"
                                    "- {id: 4, theme: lava, portrait: two, face: 30}\n");
  REQUIRE(seats);
  CHECK(seats->player.portrait == "one");
  const DuelSeat fourth = seats->rivalWith(4);
  CHECK(fourth.theme == "lava");
  CHECK(fourth.back == "snowflake");
  CHECK(fourth.portrait == "two");
  CHECK(fourth.face == 30);
  CHECK_FALSE(seats->rivalWith(5).face);
  CHECK(seats->rivalWith(5).theme == "city");
  CHECK(seats->rivalWith(std::nullopt).portrait.empty());
}

TEST_CASE("an unknown key in a seat is an error") {
  CHECK_FALSE(parseDuelSeats("player: {}\nrival: {hat: red}\n"));
}
