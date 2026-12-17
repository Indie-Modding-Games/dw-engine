#include <BattleBoostedMoves.hpp>
#include <DigimonTable.hpp>
#include <PartnerStatusView.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "packages/game/battle/tests/fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"

namespace {

using dwe::game::partner::Condition;
using dwe::game::partner::Stat;

dwe::session::PartnerView statusPartner() {
  dwe::session::PartnerView view;
  view.species = "hero";
  view.ageDays = 4;
  view.lives = 3;
  view.stats[Stat::Hp] = 1200;
  view.stats[Stat::Mp] = 800;
  view.stats[Stat::Offense] = 120;
  view.stats[Stat::Defense] = 90;
  view.stats[Stat::Speed] = 70;
  view.stats[Stat::Brain] = 60;
  view.currentHp = 1000;
  view.currentMp = 750;
  view.meters.weight = {.value = 21, .min = 5, .max = 99};
  view.meters.happiness = {.value = -10, .min = -100, .max = 100};
  view.meters.discipline = {.value = 40, .min = 0, .max = 100};
  view.meters.virusBar = {.value = 2, .min = 0, .max = 16};
  view.meters.tiredness = {.value = 35, .min = 0, .max = 100};
  view.record.careMistakes = 4;
  view.conditions.set(Condition::Hungry);
  view.conditions.set(Condition::Sick);
  return view;
}

} // namespace

TEST_CASE("the status page shows what the original's does, in its order") {
  dwe::assets::DigimonTable species;
  dwe::assets::DigimonRow hero;
  hero.id = "hero";
  hero.index = 3;
  species.digimon.push_back(hero);
  const dwe::screens::NameKeys names{&species, nullptr, nullptr};

  const auto view = dwe::screens::partnerStatusViewOf(statusPartner(), names);
  CHECK(view.nameKey == "species.digimon_names.hero");
  CHECK(view.ageDays == 4);
  CHECK(view.weight == 21);
  CHECK(view.lives == 3);
  CHECK(view.hp == 1000);
  CHECK(view.maxHp == 1200);
  CHECK(view.mp == 750);
  CHECK(view.maxMp == 800);
  // game_menu.c: renderDigimonStatsView: the HP and MP bars show the maximums over 9999, the stat
  // bars over 999.
  CHECK(view.pools.at(0) == dwe::screens::MeterView{.labelKey = "main.stat_labels.0000",
                                                    .value = 1200,
                                                    .min = 0,
                                                    .max = 9999,
                                                    .twoTone = false});
  CHECK(view.pools.at(1).labelKey == "main.stat_labels.0001");
  CHECK(view.pools.at(1).value == 800);
  CHECK(view.stats.at(0) == dwe::screens::MeterView{.labelKey = "main.stat_labels.0002",
                                                    .value = 120,
                                                    .min = 0,
                                                    .max = 999,
                                                    .twoTone = false});
  CHECK(view.stats.at(3).labelKey == "main.stat_labels.0005");
  REQUIRE(view.meters.size() == 3);
  CHECK(view.meters[0] == dwe::screens::MeterView{.labelKey = "partner_menu.happiness",
                                                  .value = -10,
                                                  .min = -100,
                                                  .max = 100,
                                                  .twoTone = true});
  // game_menu.c: renderDigimonStatsView: happiness and discipline are two-tone bars, the virus bar
  // a plain one.
  CHECK(view.meters[1].twoTone);
  CHECK(view.meters[2].labelKey == "partner_menu.virus");
  CHECK_FALSE(view.meters[2].twoTone);
  CHECK(view.conditionKeys ==
        std::vector<std::string>{"partner_menu.condition.hungry", "partner_menu.condition.sick"});

  const auto settings = dwe::screens::settingsOf(view);
  CHECK(std::ranges::any_of(settings, [](const dwe::screens::ScreenSetting& setting) {
    return setting.name == "partner.condition.1.key";
  }));
  CHECK(std::ranges::any_of(settings, [](const dwe::screens::ScreenSetting& setting) {
    return setting.name == "partner.pool.1.max";
  }));
}

TEST_CASE("the status page names the species' favourite food, empty for a species without one") {
  const auto& items = dwe::game::inventory::testing::fixtureItems();
  const dwe::screens::NameKeys names{nullptr, &items, nullptr};
  auto view = dwe::screens::partnerStatusViewOf(statusPartner(), names);
  CHECK(view.favoriteFoodKey.empty());
  dwe::screens::setFavoriteFood(view, dwe::game::inventory::testing::Bun, names);
  CHECK(view.favoriteFoodKey == names.item(dwe::game::inventory::testing::Bun));
  CHECK_FALSE(view.favoriteFoodKey.empty());
  const auto settings = dwe::screens::settingsOf(view);
  CHECK(std::ranges::any_of(settings, [&](const dwe::screens::ScreenSetting& setting) {
    return setting.name == "partner.favorite_food" &&
           setting.value == dwe::ui::UiValue{view.favoriteFoodKey};
  }));
  dwe::screens::setFavoriteFood(view, std::nullopt, names);
  CHECK(view.favoriteFoodKey.empty());
  // An id the item table does not know names nothing either.
  dwe::screens::setFavoriteFood(view, "no_such_item", names);
  CHECK(view.favoriteFoodKey.empty());
}

TEST_CASE("the status page's extras carry the tiredness and the care mistakes the original hides") {
  const dwe::screens::NameKeys names{nullptr, nullptr, nullptr};
  const auto view = dwe::screens::partnerStatusViewOf(statusPartner(), names);
  CHECK(view.tiredness == dwe::screens::MeterView{.labelKey = "partner_menu.tiredness",
                                                  .value = 35,
                                                  .min = 0,
                                                  .max = 100,
                                                  .twoTone = false});
  CHECK(view.careMistakes == 4);
  // The original's three bars stay as they are; the tiredness is not one of them.
  CHECK(view.meters.size() == 3);

  const auto settings = dwe::screens::settingsOf(view);
  const auto valueOf = [&settings](std::string_view name) -> const dwe::screens::ScreenSetting* {
    const auto found =
        std::ranges::find_if(settings, [name](const dwe::screens::ScreenSetting& setting) {
          return setting.name == name;
        });
    return found == settings.end() ? nullptr : &*found;
  };
  const auto* tired = valueOf("partner.tiredness.value");
  REQUIRE(tired != nullptr);
  CHECK(std::get<double>(tired->value) == doctest::Approx(35.0));
  const auto* top = valueOf("partner.tiredness.max");
  REQUIRE(top != nullptr);
  CHECK(std::get<double>(top->value) == doctest::Approx(100.0));
  const auto* label = valueOf("partner.tiredness.label");
  REQUIRE(label != nullptr);
  CHECK(std::get<std::string>(label->value) == "partner_menu.tiredness");
  const auto* mistakes = valueOf("partner.care_mistakes");
  REQUIRE(mistakes != nullptr);
  CHECK(std::get<double>(mistakes->value) == doctest::Approx(4.0));
}

TEST_CASE("the status page's extras carry the battles, the lifetime, the evolution counter and the "
          "waking hours") {
  auto partnerView = statusPartner();
  partnerView.record.battles = 7;
  partnerView.lifetimeHoursLeft = 353;
  partnerView.record.evolutionHours = 5;
  partnerView.schedule.wakeHour = 8;
  partnerView.schedule.wakeMinute = 0;
  partnerView.schedule.sleepyHour = 20;
  partnerView.schedule.sleepyMinute = 30;
  const dwe::screens::NameKeys names{nullptr, nullptr, nullptr};
  auto view = dwe::screens::partnerStatusViewOf(partnerView, names);
  CHECK(view.life.battles == 7);
  CHECK(view.life.lifetimeHours == 353);
  CHECK(view.life.evolutionHours == 5);
  // The check's hours come from the evolution rules, which the menu adds; the view alone has none.
  CHECK_FALSE(view.life.evolutionCheckHours.has_value());
  CHECK(view.life.wakeHour == 8);
  CHECK(view.life.sleepyHour == 20);
  CHECK(view.life.sleepyMinute == 30);

  const auto numberOf = [](const dwe::screens::ScreenSettings& settings, std::string_view name) {
    const auto found =
        std::ranges::find_if(settings, [name](const dwe::screens::ScreenSetting& setting) {
          return setting.name == name;
        });
    REQUIRE(found != settings.end());
    return std::get<double>(found->value);
  };
  const auto settings = dwe::screens::settingsOf(view);
  CHECK(numberOf(settings, "partner.battles") == doctest::Approx(7.0));
  CHECK(numberOf(settings, "partner.lifetime_hours") == doctest::Approx(353.0));
  CHECK(numberOf(settings, "partner.evolution.hours") == doctest::Approx(5.0));
  // A level that never evolves on its own publishes -1, which the page shows as the counter alone.
  CHECK(numberOf(settings, "partner.evolution.check_hours") == doctest::Approx(-1.0));
  CHECK(numberOf(settings, "partner.awake.wake_hour") == doctest::Approx(8.0));
  CHECK(numberOf(settings, "partner.awake.wake_minute") == doctest::Approx(0.0));
  CHECK(numberOf(settings, "partner.awake.sleepy_hour") == doctest::Approx(20.0));
  CHECK(numberOf(settings, "partner.awake.sleepy_minute") == doctest::Approx(30.0));

  view.life.evolutionCheckHours = 72;
  CHECK(numberOf(dwe::screens::settingsOf(view), "partner.evolution.check_hours") ==
        doctest::Approx(72.0));
}

TEST_CASE("evolution timer info: the hours left to the check, never below 0") {
  using dwe::screens::evolutionHoursLeft;
  CHECK(evolutionHoursLeft(29, 72) == std::optional<std::int32_t>{43});
  CHECK(evolutionHoursLeft(72, 72) == std::optional<std::int32_t>{0});
  CHECK(evolutionHoursLeft(90, 72) == std::optional<std::int32_t>{0});
  CHECK_FALSE(evolutionHoursLeft(30, std::nullopt));
}

TEST_CASE("evolution timer info: life is short below the evolution's wait or at 24 hours") {
  using dwe::screens::lifeIsShort;
  CHECK(lifeIsShort(40, 43));
  CHECK_FALSE(lifeIsShort(43, 43));
  CHECK_FALSE(lifeIsShort(100, 43));
  CHECK(lifeIsShort(24, std::nullopt));
  CHECK(lifeIsShort(10, 0));
  CHECK_FALSE(lifeIsShort(25, std::nullopt));
  CHECK_FALSE(lifeIsShort(25, 0));
}

TEST_CASE("evolution timer info: the page's settings carry the hours left and the short life") {
  dwe::screens::PartnerStatusView view;
  view.life.evolutionHours = 29;
  view.life.evolutionCheckHours = 72;
  view.life.lifetimeHours = 40;
  const auto settings = dwe::screens::settingsOf(view);
  const auto valueOf = [&settings](std::string_view name) {
    const auto found =
        std::ranges::find_if(settings, [name](const dwe::screens::ScreenSetting& setting) {
          return setting.name == name;
        });
    REQUIRE(found != settings.end());
    return found->value;
  };
  CHECK(std::get<double>(valueOf("partner.evolution.hours_left")) == doctest::Approx(43.0));
  CHECK(std::get<bool>(valueOf("partner.life_short")));
  view.life.evolutionCheckHours.reset();
  view.life.lifetimeHours = 300;
  const auto never = dwe::screens::settingsOf(view);
  const auto left = std::ranges::find_if(never, [](const dwe::screens::ScreenSetting& setting) {
    return setting.name == "partner.evolution.hours_left";
  });
  REQUIRE(left != never.end());
  CHECK(std::get<double>(left->value) == doctest::Approx(-1.0));
}

TEST_CASE(
    "the tech page shows the partner's boosted technique with its boosted values, and only it") {
  dwe::game::battle::MoveCatalog catalog = battle_test::testCatalog();
  const dwe::game::battle::BoostedMoveRules rules{
      .powerPercent = 125, .mpCostPercent = 75, .species = {}};
  const auto punch = catalog.addBoosted(*catalog.find("punch"), rules);
  // Another species' boosted shot sits in the catalog too: the grid keeps the table's.
  catalog.addBoosted(*catalog.find("shot"), rules);
  dwe::game::battle::Combatant partner;
  partner.moves.at(0) = "punch";
  partner.moves.at(1) = "shot";
  partner.moveVariants.emplace("punch", punch);
  const dwe::screens::NameKeys names{nullptr, nullptr, &catalog};

  dwe::screens::PartnerStatusView view;
  view.techniques = dwe::screens::equippedTechniqueViewsOf(partner, catalog, names);
  REQUIRE(view.techniques.at(0).has_value());
  CHECK(view.techniques.at(0)->boosted);
  CHECK(view.techniques.at(0)->power == 37);
  CHECK(view.techniques.at(0)->mpCost == 12);
  REQUIRE(view.techniques.at(1).has_value());
  CHECK_FALSE(view.techniques.at(1)->boosted);
  CHECK(view.techniques.at(1)->power == 40);

  dwe::assets::DigimonRow species;
  species.id = "hero";
  species.moves.at(0) = "punch";
  species.moves.at(1) = "shot";
  const dwe::session::PartnerMoves moves{.learned = {"punch", "shot"}, .equipped = {0, 1}};
  dwe::screens::setTechniqueChoices(view, species, moves, catalog, partner.moveVariants, names);
  // The fire block's first cells: punch (index 0) and shot (index 1).
  const auto& punchCell = view.techniqueChoices.at(0);
  REQUIRE(punchCell.technique.has_value());
  CHECK(punchCell.technique->boosted);
  CHECK(punchCell.technique->power == 37);
  const auto& shotCell = view.techniqueChoices.at(1);
  REQUIRE(shotCell.technique.has_value());
  CHECK_FALSE(shotCell.technique->boosted);
  CHECK(shotCell.technique->power == 40);
  CHECK(std::ranges::count_if(view.techniqueChoices, [](const auto& cell) {
          return cell.technique && cell.technique->boosted;
        }) == 1);

  const auto settings = dwe::screens::settingsOf(view);
  const auto valueOf = [&](std::string_view name) {
    const auto found = std::ranges::find(settings, name, &dwe::screens::ScreenSetting::name);
    REQUIRE(found != settings.end());
    return found->value;
  };
  CHECK(std::get<bool>(valueOf("partner.technique.0.boosted")));
  CHECK_FALSE(std::get<bool>(valueOf("partner.technique.1.boosted")));
  CHECK(std::get<bool>(valueOf("partner.technique.choice.0.boosted")));
  CHECK_FALSE(std::get<bool>(valueOf("partner.technique.choice.1.boosted")));
}
