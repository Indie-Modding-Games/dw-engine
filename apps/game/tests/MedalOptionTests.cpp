#include <MedalTable.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

#include "GamePackUi.hpp"
#include "collections/MedalGridPublisher.hpp"

namespace dwe::app {

TEST_CASE("a medal of a game option leaves the grid while the option is off") {
  const test::GamePackUi screen{"en"};
  auto table = assets::loadMedalTable(*screen.files);
  REQUIRE_MESSAGE(table.has_value(), table.error().message);
  REQUIRE(table->has_value());
  const auto& medals = (*table)->medals;
  REQUIRE(medals.size() == 2);
  CHECK(medals.front().id == "game:master_carer");
  CHECK(medals.front().option == "poop_cleanup");

  CHECK(medals.back().id == "game:card_collector");
  CHECK(medals.back().option == "card_shop");

  CHECK(offeredMedals(**table, *screen.ui) == std::vector<std::size_t>{0, 1});
  screen.ui->setSetting("poop_cleanup", false);
  CHECK(offeredMedals(**table, *screen.ui) == std::vector<std::size_t>{1});
  screen.ui->setSetting("poop_cleanup", true);
  screen.ui->setSetting("card_shop", false);
  CHECK(offeredMedals(**table, *screen.ui) == std::vector<std::size_t>{0});
  screen.ui->setSetting("card_shop", true);
  screen.ui->setSetting("options.available.card_shop", false);
  CHECK(offeredMedals(**table, *screen.ui) == std::vector<std::size_t>{0});
}

TEST_CASE("a medal of no option stays in the grid whatever the options") {
  const test::GamePackUi screen{"en"};
  assets::MedalTable table;
  table.medals.resize(2);
  table.medals[0].id = "plain";
  table.medals[1].id = "kept";
  table.medals[1].option = "extra_toilets";
  screen.ui->setSetting("extra_toilets", false);
  CHECK(offeredMedals(table, *screen.ui) == std::vector<std::size_t>{0});
  screen.ui->setSetting("poop_cleanup", false);
  CHECK(offeredMedals(table, *screen.ui) == std::vector<std::size_t>{0});
}

} // namespace dwe::app
