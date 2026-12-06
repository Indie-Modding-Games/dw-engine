#include <ItemMenuCursor.hpp>

#include <doctest/doctest.h>

#include <cstdint>

using dwe::screens::ItemMenuCursor;

TEST_CASE("item menu: the cursor stops at the first and the last of the rows") {
  constexpr std::int32_t Rows = 3;
  ItemMenuCursor cursor;
  // itemMenuCursorUp and itemMenuCursorDown: the list does not wrap.
  cursor.up();
  CHECK(cursor.row == 0);
  cursor.down(Rows);
  cursor.down(Rows);
  CHECK(cursor.row == 2);
  cursor.down(Rows);
  CHECK(cursor.row == 2);
  cursor.up();
  CHECK(cursor.row == 1);
  // An empty list keeps the cursor on the first row.
  ItemMenuCursor empty;
  empty.down(0);
  CHECK(empty.row == 0);
}
