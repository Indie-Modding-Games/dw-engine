#include <FieldQueries.hpp>

#include <doctest/doctest.h>
#include <testing/FakeFieldQueries.hpp>

namespace dwe::features::field {

TEST_CASE("field queries: the fake shows the map it entered and counts the changes") {
  FakeFieldQueries fake;
  const FieldQueries& queries = fake;
  CHECK(queries.mapSerial() == 0);
  CHECK(queries.mapNameKey().empty());
  fake.enter({}, "map.jungle", {.exit = 2, .trigger = 7});
  CHECK(queries.mapSerial() == 1);
  CHECK(queries.mapNameKey() == "map.jungle");
  CHECK(queries.mapArrival().exit == 2);
  CHECK(queries.mapArrival().trigger == 7);
  CHECK_FALSE(queries.lastMapChange().has_value());
  CHECK(queries.mapTable() == nullptr);
}

TEST_CASE("field queries: the fake names the maps it was told of, none else") {
  FakeFieldQueries fake;
  fake.nameMap("map01", "map.plains");
  const FieldQueries& queries = fake;
  CHECK(queries.nameKeyOf("map01") == "map.plains");
  CHECK(queries.nameKeyOf("map02").empty());
}

} // namespace dwe::features::field
