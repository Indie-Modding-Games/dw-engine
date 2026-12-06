#include <doctest/doctest.h>

#include <cstdint>

#include "talk/BirdCursor.hpp"

namespace dwe::features::bird_transport {

TEST_CASE("bird transport: R1 held jumps the cursor to the first or the last place") {
  constexpr std::int32_t Rows = 6;
  BirdCursor cursor;
  cursor.move(false, Rows);
  CHECK(cursor.row == 1);
  // itemMenuCursorTop and itemMenuCursorBottom.
  cursor.jumpHeld = true;
  cursor.move(false, Rows);
  CHECK(cursor.row == 5);
  cursor.move(true, Rows);
  CHECK(cursor.row == 0);
  // An empty list keeps the cursor on the first row.
  cursor.move(false, 0);
  CHECK(cursor.row == 0);
}

} // namespace dwe::features::bird_transport
