#include <MedalTable.hpp>

#include <doctest/doctest.h>

#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace {

// Made-up rows in the shape dwx extracts.
constexpr std::string_view MedalDocument = R"(medals:
- id: "first_cup"
  index: 0
  name: "First Cup"
  description:
  - "Line one"
  - "Line two"
  - ""
- id: "short"
  index: 4
  name: "Short"
  description:
  - "Only one"
)";

} // namespace

TEST_CASE("the medal table reads each medal's name and its three lines") {
  const auto table = dwe::assets::parseMedalTable(MedalDocument);
  REQUIRE_MESSAGE(table.has_value(), (table ? std::string{} : table.error().message));
  REQUIRE(table->medals.size() == 2);
  const auto* first = table->find(0);
  REQUIRE(first != nullptr);
  CHECK(first->name == "First Cup");
  CHECK(first->description[1] == "Line two");
  const auto* shorter = table->find(4);
  REQUIRE(shorter != nullptr);
  CHECK(shorter->description[0] == "Only one");
  CHECK(shorter->description[2].empty());
  CHECK(table->find(1) == nullptr);
}

TEST_CASE("the medal table refuses a medal listed twice or with four lines") {
  CHECK_FALSE(dwe::assets::parseMedalTable(R"(medals:
- {id: "a", index: 1, name: "A", description: []}
- {id: "b", index: 1, name: "B", description: []}
)")
                  .has_value());
  CHECK_FALSE(dwe::assets::parseMedalTable(R"(medals:
- {id: "a", index: 1, name: "A", description: ["1", "2", "3", "4"]}
)")
                  .has_value());
}

namespace {

dwe::assets::MedalTable medalParsed(std::string_view yaml) {
  auto table = dwe::assets::parseMedalTable(yaml);
  REQUIRE_MESSAGE(table.has_value(), (table ? std::string{} : table.error().message));
  return std::move(*table);
}

} // namespace

TEST_CASE("a secret medal keeps its hint; every medal is shown by default") {
  const dwe::assets::MedalTable table = medalParsed(R"(medals:
- {id: "a", index: 1, name: "A", description: [], hidden: true, hint: "Fish in the rain"}
- {id: "b", index: 2, name: "B", description: []}
)");
  CHECK(table.find(1)->hidden);
  CHECK(table.find(1)->hint == "Fish in the rain");
  CHECK_FALSE(table.find(2)->hidden);
  CHECK(table.find(2)->hint.empty());
  CHECK_FALSE(dwe::assets::parseMedalTable(R"(medals:
- {id: "a", index: 1, name: "A", description: [], hidden: maybe}
)")
                  .has_value());
}

TEST_CASE("a medal's tiers climb, at most four, each with an optional tint") {
  const dwe::assets::MedalTable table = medalParsed(R"(medals:
- id: "a"
  index: 1
  name: "A"
  description: []
  tiers:
  - {id: bronze, at: 10, tint: "#c08040"}
  - {id: silver, at: 50}
- {id: "b", index: 2, name: "B", description: []}
)");
  const auto& tiers = table.find(1)->tiers;
  REQUIRE(tiers.size() == 2);
  CHECK(tiers[0].id == "bronze");
  CHECK(tiers[0].at == 10);
  CHECK(tiers[0].tint == "#c08040");
  CHECK(tiers[1].tint.empty());
  CHECK(table.find(2)->tiers.empty());
  const auto broken = [](std::string_view tiers) {
    return !dwe::assets::parseMedalTable(
                std::format("medals:\n- {{id: a, index: 1, name: A, description: [], tiers: {}}}\n",
                            tiers))
                .has_value();
  };
  CHECK(broken("[{id: x, at: 5}, {id: y, at: 5}]"));
  CHECK(broken("[{id: x, at: 0}]"));
  CHECK(broken("[]"));
  CHECK(broken("[{id: a, at: 1}, {id: b, at: 2}, {id: c, at: 3}, {id: d, at: 4}, {id: e, at: 5}]"));
  CHECK(broken("[{id: x, at: 5, colour: red}]"));
}
