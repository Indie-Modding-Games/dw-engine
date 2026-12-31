#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include "drawn_clips/DrawnClipsTries.hpp"

TEST_CASE("making the drawn clips is given up after two starts it ended") {
  const dwe::test_support::TempFolder folder;
  const auto archive = folder.path() / "cache" / "drawn_clips.pak";
  const dwe::app::DrawnClipsTries tries{archive, "version: 1\n"};

  CHECK_FALSE(tries.spent());
  tries.begin();
  CHECK_FALSE(tries.spent());
  tries.begin();
  CHECK(tries.spent());

  SUBCASE("another version of them counts from zero") {
    CHECK_FALSE(dwe::app::DrawnClipsTries{archive, "version: 2\n"}.spent());
  }
  SUBCASE("a start that lives through it clears the count") {
    tries.end();
    CHECK_FALSE(tries.spent());
  }
}
