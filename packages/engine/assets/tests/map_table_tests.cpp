#include <MapTable.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "AssetsTestValues.hpp"
#include "map_documents.hpp"

using dwe::assets::testing::FixtureTable;

namespace {

using dwe::assets::testing::errorOf;

} // namespace

TEST_CASE("the map table reads every map and its tables") {
  const auto table = dwe::assets::parseMapTable(FixtureTable);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  REQUIRE(table->maps.size() == 3);

  const dwe::assets::MapEntry* town = table->find("twna01");
  REQUIRE(town != nullptr);
  CHECK(town->index == 104);
  CHECK(town->filename == "TWNA01");
  CHECK(town->flags == 137);
  CHECK_FALSE(town->fixedTimeOfDay);
  CHECK(town->toilet == std::optional<std::int32_t>{1});
  CHECK_FALSE(town->doors.has_value());
  CHECK(table->displayName(*town) == "Test Town");
  CHECK(table->doorsOf(*town) == nullptr);

  const dwe::assets::MapEntry* house = table->findByIndex(118);
  REQUIRE(house != nullptr);
  CHECK(house->id == "room08");
  CHECK(house->fixedTimeOfDay);
  CHECK(table->displayName(*house) == "Test Cabin");
  const dwe::assets::MapDoorSet* doors = table->doorsOf(*house);
  REQUIRE(doors != nullptr);
  CHECK_FALSE(doors->doors[0].modelId.has_value());
  CHECK(doors->doors[1].modelId == std::optional<std::int32_t>{4});
  CHECK(doors->doors[5].rotation == -1024);

  const dwe::assets::MapEntry* empty = table->find("map_119");
  REQUIRE(empty != nullptr);
  CHECK_FALSE(empty->hasFile());
  CHECK(table->displayName(*empty).empty());
  CHECK(table->find("nowhere") == nullptr);
  CHECK(table->findByIndex(5) == nullptr);

  REQUIRE(table->toilets.size() == 2);
  CHECK(table->toilets[1].x2 == -3300);
  REQUIRE(table->lightUpdates.size() == 2);
  CHECK(table->lightUpdates[0].map == "twnb04");
  CHECK_FALSE(table->lightUpdates[0].trigger.has_value());
  CHECK(table->lightUpdates[1].map == "300");
  CHECK(table->lightUpdates[1].trigger == std::optional<std::int32_t>{7});
}

TEST_CASE("a toilet's points turn the original's z the other way into world space") {
  // TOILET_DATA[8], File City's: the cell the player stands on is (32, 75), world z 2500 to 2600,
  // so its points are at world z 1930 and 1260, not -1930 and -1260.
  const dwe::assets::MapToilet toilet{
      .index = 8, .x1 = -2122, .z1 = -1930, .x2 = -2256, .z2 = -1260};
  const glm::vec3 first = toilet.firstPoint(-12.0F);
  CHECK(first.x == doctest::Approx(-2122.0F));
  CHECK(first.y == doctest::Approx(-12.0F));
  CHECK(first.z == doctest::Approx(1930.0F));
  const glm::vec3 second = toilet.secondPoint(0.0F);
  CHECK(second.x == doctest::Approx(-2256.0F));
  CHECK(second.z == doctest::Approx(1260.0F));
}

TEST_CASE("a broken map table is refused") {
  SUBCASE("a missing key") {
    std::string text{FixtureTable};
    text.replace(text.find("  sound_id: 9\n"), 14, "");
    const auto table = dwe::assets::parseMapTable(text);
    REQUIRE_FALSE(table.has_value());
    CHECK(table.error().message.find("'sound_id'") != std::string::npos);
  }
  SUBCASE("a map listed twice") {
    std::string text{FixtureTable};
    text.replace(text.find("\"room08\""), 8, "\"twna01\"");
    const auto table = dwe::assets::parseMapTable(text);
    REQUIRE_FALSE(table.has_value());
    CHECK(table.error().message.find("listed twice") != std::string::npos);
  }
  SUBCASE("a door set without six doors") {
    std::string text{FixtureTable};
    const std::size_t line = text.find("  - {model_id: 5");
    text.erase(line, text.find('\n', line) + 1 - line);
    const auto table = dwe::assets::parseMapTable(text);
    REQUIRE_FALSE(table.has_value());
    CHECK(table.error().message.find("6 items") != std::string::npos);
  }
}

TEST_CASE(
    "a map entry may say it is concave, has mist, is a finished picture or names a cup's arena or "
    "its weather area and the map it evolves as") {
  std::string text{FixtureTable};
  text.replace(text.find("  loading_name: 2\n"), 18,
               "  loading_name: 2\n  concave: true\n  mist: true\n  arena: 1\n  climate: meadows\n"
               "  finished_picture: false\n  evolves_as: room08\n");
  const auto table = dwe::assets::parseMapTable(text);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const dwe::assets::MapEntry* marked = table->find("twna01");
  REQUIRE(marked != nullptr);
  CHECK(marked->concave);
  CHECK(marked->mist);
  CHECK(marked->arena == std::optional<std::int32_t>{1});
  CHECK(marked->climate == "meadows");
  CHECK(marked->evolvesAs == "room08");
  CHECK(marked->finishedPicture == std::optional{false});
  const dwe::assets::MapEntry* plain = table->find("room08");
  REQUIRE(plain != nullptr);
  CHECK_FALSE(plain->concave);
  CHECK_FALSE(plain->mist);
  CHECK_FALSE(plain->arena.has_value());
  CHECK(plain->climate.empty());
  CHECK(plain->evolvesAs.empty());
  CHECK_FALSE(plain->finishedPicture.has_value());

  std::string negative{FixtureTable};
  negative.replace(negative.find("  loading_name: 2\n"), 18, "  loading_name: 2\n  arena: -1\n");
  CHECK(errorOf(dwe::assets::parseMapTable(negative)).contains("arena counts from 0"));
}

TEST_CASE("a map entry may bring its own toilet, before the one it names") {
  constexpr std::string_view Loading = "  loading_name: 2\n";
  std::string text{FixtureTable};
  text.replace(text.find(Loading), Loading.size(),
               "  loading_name: 2\n  toilet_points: {x1: 100, z1: -200, x2: 100, z2: 300}\n");
  const auto table = dwe::assets::parseMapTable(text);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const dwe::assets::MapToilet* own = table->toiletOf(*table->find("twna01"), {});
  REQUIRE(own != nullptr);
  CHECK(own->x1 == 100);
  CHECK(own->z2 == 300);
  CHECK(table->toiletOf(*table->find("room08"), {}) == nullptr);

  const auto plain = dwe::assets::parseMapTable(FixtureTable);
  REQUIRE_MESSAGE(plain.has_value(), errorOf(plain));
  const dwe::assets::MapToilet* named = plain->toiletOf(*plain->find("twna01"), {});
  REQUIRE(named != nullptr);
  CHECK(named->x2 == -3300);

  std::string half{FixtureTable};
  half.replace(half.find(Loading), Loading.size(),
               "  loading_name: 2\n  toilet_points: {x1: 100, z1: -200}\n");
  CHECK(errorOf(dwe::assets::parseMapTable(half)).contains("'x2'"));
}

TEST_CASE("a map with several toilets of its own gives the partner the nearest one") {
  const auto tableWith = [](std::string_view points) {
    constexpr std::string_view Loading = "  loading_name: 2\n";
    std::string text{FixtureTable};
    text.insert(text.find(Loading) + Loading.size(), std::format("  toilet_points: {}\n", points));
    return dwe::assets::parseMapTable(text);
  };
  const auto table = tableWith("[{x1: -900, z1: 100, x2: -900, z2: 300}, "
                               "{x1: 700, z1: 100, x2: 700, z2: 300}]");
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const dwe::assets::MapEntry& map = *table->find("twna01");
  REQUIRE(map.ownToilets.size() == 2);
  CHECK(table->toiletOf(map, {-150.0F, 0.0F, -100.0F})->x2 == -900);
  CHECK(table->toiletOf(map, {-50.0F, 0.0F, -100.0F})->x2 == 700);

  CHECK(errorOf(tableWith("[]")).contains("at least one toilet"));
  CHECK(errorOf(tableWith("[{x1: 1, z1: 2, x2: 3}]")).contains("'z2'"));
  CHECK(errorOf(tableWith("[5]")).contains("toilet points"));
  CHECK_FALSE(tableWith("7").has_value());
}
