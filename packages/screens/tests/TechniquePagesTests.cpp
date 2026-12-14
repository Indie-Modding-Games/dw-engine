#include <DigimonTable.hpp>
#include <PartnerStatusView.hpp>
#include <ScreenSettings.hpp>
#include <TechniquePages.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "packages/game/battle/tests/fixture.hpp"

namespace {

using dwe::game::battle::MoveCatalog;

// The test table with a pack's two techniques of an added specialty (special 7) and one of a base
// specialty that can be learned.
const MoveCatalog& packCatalog() {
  static const MoveCatalog catalog = [] {
    const dwe::assets::MoveTable table = battle_test::testMoveTable();
    std::vector<dwe::assets::MoveEntry> moves{table.entries().begin(), table.entries().end()};
    moves.push_back(battle_test::testMove("test:glow", 200, battle_test::Melee, 30, 5, 0, 7));
    moves.push_back(
        battle_test::testMove("test:flare", 201, battle_test::Ranged, 60, 9, battle_test::Near, 7));
    moves.push_back(battle_test::testMove("test:ember", 202, battle_test::Melee, 25, 4, 0, 0));
    moves.back().learnChances = dwe::assets::LearnChances{10, 10, 10};
    moves.push_back(battle_test::testMove("test:hidden", 203, battle_test::Melee, 25, 4, 0, 0));
    auto built =
        MoveCatalog::build(dwe::assets::MoveTable{std::move(moves)}, battle_test::originalRules());
    REQUIRE_MESSAGE(built, battle_test::errorOf(built));
    return std::move(*built);
  }();
  return catalog;
}

const std::vector<dwe::ruleset::AddedSpecialty> Light{{.id = "light",
                                                       .nameKey = "test.light",
                                                       .icon = "/ui/test/light.png",
                                                       .spark = std::nullopt,
                                                       .techniques = {"test:flare", "test:glow"},
                                                       .attack = {},
                                                       .defense = {}}};

dwe::ui::UiValue settingValue(const dwe::screens::ScreenSettings& settings, std::string_view name) {
  const auto named = [name](const dwe::screens::ScreenSetting& setting) {
    return setting.name == name;
  };
  const auto found = std::ranges::find_if(settings, named);
  REQUIRE(found != settings.end());
  return found->value;
}

const dwe::game::battle::MoveVariants NoVariants{};
const dwe::session::PartnerMoves NoMoves{};

} // namespace

TEST_CASE("the original's techniques alone keep the grid to one page") {
  const auto layout = dwe::screens::techniquePagesOf(battle_test::testCatalog(), {});
  CHECK(layout.cells.empty());
  CHECK(layout.rowSpecials.empty());
}

TEST_CASE("a pack's techniques fill a second page, a row per specialty") {
  const MoveCatalog& catalog = packCatalog();
  const auto layout = dwe::screens::techniquePagesOf(catalog, Light);
  REQUIRE(layout.rowSpecials.size() == dwe::screens::TechniqueGridRows);
  CHECK(layout.rowSpecials.at(0) == 0);
  CHECK(layout.rowSpecials.at(1) == 7);
  CHECK(layout.rowSpecials.at(2) == -1);
  REQUIRE(layout.cells.size() == dwe::screens::TechniquePageCells);
  CHECK(layout.cells.at(0) == catalog.find("test:ember"));
  CHECK_FALSE(layout.cells.at(1).has_value());
  CHECK(layout.cells.at(8) == catalog.find("test:flare"));
  CHECK(layout.cells.at(9) == catalog.find("test:glow"));
}

TEST_CASE("the partner's pages and settings grow by the pack's page") {
  const MoveCatalog& catalog = packCatalog();
  const dwe::screens::NameKeys names{nullptr, nullptr, &catalog};
  dwe::assets::DigimonRow species;
  species.id = "hero";
  species.moves.at(0) = "test:glow";
  const dwe::session::PartnerMoves moves{.learned = {"test:glow"}, .equipped = {0}};
  const dwe::screens::TechniquePagesView pages =
      dwe::screens::techniquePagesViewOf(Light, {.species = &species,
                                                 .moves = &moves,
                                                 .catalog = &catalog,
                                                 .variants = &NoVariants,
                                                 .names = &names});
  REQUIRE(pages.choices.size() == dwe::screens::TechniquePageCells);
  CHECK(dwe::screens::techniquePageCount(pages) == 2);
  const auto& glow = pages.choices.at(9);
  CHECK(glow.known);
  CHECK(glow.available);
  CHECK(glow.equipped);
  CHECK(glow.special == 7);
  dwe::screens::ScreenSettings settings;
  dwe::screens::addTechniquePageSettings(settings, pages);
  CHECK(std::get<double>(settingValue(settings, "partner.technique.pages")) == 2);
  CHECK(std::get<double>(settingValue(settings, "partner.technique.row.8.special")) == 7);
  CHECK(std::get<std::string>(settingValue(settings, "partner.specialty.7.icon")) ==
        "/ui/test/light.png");
  CHECK(std::get<bool>(settingValue(settings, "partner.technique.choice.65.known")));
}

TEST_CASE("without a pack's techniques the grid stays the original's one page") {
  const dwe::screens::NameKeys names{nullptr, nullptr, &battle_test::testCatalog()};
  dwe::assets::DigimonRow species;
  species.id = "hero";
  const dwe::screens::TechniquePagesView pages =
      dwe::screens::techniquePagesViewOf({}, {.species = &species,
                                              .moves = &NoMoves,
                                              .catalog = &battle_test::testCatalog(),
                                              .variants = &NoVariants,
                                              .names = &names});
  CHECK(pages.choices.empty());
  CHECK(dwe::screens::techniquePageCount(pages) == 1);
  dwe::screens::ScreenSettings settings;
  dwe::screens::addTechniquePageSettings(settings, pages);
  CHECK(settings.size() == 1);
}
