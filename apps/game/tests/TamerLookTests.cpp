#include <doctest/doctest.h>

#include <string>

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
