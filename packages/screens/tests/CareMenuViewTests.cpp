#include <CareMenuView.hpp>
#include <FieldHudView.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>

#include "packages/game/inventory/tests/fixture.hpp"
#include "packages/screens/tests/ScreensTestFixture.hpp"

namespace {

using dwe::game::partner::Condition;
using dwe::game::partner::Stat;
using dwe::screens::CareNeed;
using dwe::screens::CareRow;

constexpr std::int64_t Hour = 3600;

dwe::session::PartnerView healthy() {
  dwe::session::PartnerView view;
  view.alive = true;
  view.stats[Stat::Hp] = 1000;
  view.stats[Stat::Mp] = 500;
  view.currentHp = 1000;
  view.currentMp = 500;
  return view;
}

const dwe::ui::UiValue* careValue(const dwe::screens::ScreenSettings& settings,
                                  std::string_view name) {
  return screens_test::valueNamed(settings, name);
}

} // namespace

TEST_CASE("the care menu lists nothing for a partner with no needs, or one that is not alive") {
  CHECK(dwe::screens::careMenuViewOf(healthy(), Hour).rows.empty());
  auto gone = healthy();
  gone.conditions.set(Condition::Hungry);
  gone.currentHp = 0;
  gone.alive = false;
  CHECK(dwe::screens::careMenuViewOf(gone, Hour).rows.empty());
}

TEST_CASE("the care menu puts urgent rows first, each group by deadline, then low HP and MP, "
          "untimed needs, a scold") {
  auto partner = healthy();
  partner.conditions.set(Condition::Hungry);
  partner.conditions.set(Condition::NeedsToilet);
  partner.conditions.set(Condition::Tired);
  partner.conditions.set(Condition::Sick);
  partner.needDeadlines.set(Condition::Hungry, 2 * Hour);
  partner.needDeadlines.set(Condition::NeedsToilet, Hour / 2);
  partner.needDeadlines.set(Condition::Sick, 5 * Hour);
  partner.currentHp = 299;
  partner.currentMp = 149;
  partner.scoldCounts = true;
  const auto view = dwe::screens::careMenuViewOf(partner, Hour);
  REQUIRE(view.rows.size() == 7);
  CHECK(view.rows.at(0) == CareRow{.need = CareNeed::Toilet, .urgent = true});
  CHECK(view.rows.at(1) == CareRow{.need = CareNeed::Sick, .urgent = true});
  CHECK(view.rows.at(2) == CareRow{.need = CareNeed::LowHp, .urgent = true});
  CHECK(view.rows.at(3) == CareRow{.need = CareNeed::Hunger, .urgent = false});
  CHECK(view.rows.at(4) == CareRow{.need = CareNeed::LowMp, .urgent = false});
  CHECK(view.rows.at(5) == CareRow{.need = CareNeed::Tired, .urgent = false});
  CHECK(view.rows.at(6) == CareRow{.need = CareNeed::Scold, .urgent = false});
  CHECK(view.urgent());
}

TEST_CASE("an urgent low HP row sits above a hunger that is not urgent yet") {
  auto partner = healthy();
  partner.conditions.set(Condition::Hungry);
  partner.needDeadlines.set(Condition::Hungry, 2 * Hour);
  partner.currentHp = 100;
  const auto view = dwe::screens::careMenuViewOf(partner, Hour);
  REQUIRE(view.rows.size() == 2);
  CHECK(view.rows.at(0) == CareRow{.need = CareNeed::LowHp, .urgent = true});
  CHECK(view.rows.at(1) == CareRow{.need = CareNeed::Hunger, .urgent = false});
}

TEST_CASE("a tie of deadlines keeps the original bubble's order") {
  auto partner = healthy();
  partner.conditions.set(Condition::Hungry);
  partner.conditions.set(Condition::Sleepy);
  partner.needDeadlines.set(Condition::Hungry, 2 * Hour);
  partner.needDeadlines.set(Condition::Sleepy, 2 * Hour);
  const auto view = dwe::screens::careMenuViewOf(partner, Hour);
  REQUIRE(view.rows.size() == 2);
  CHECK(view.rows.at(0).need == CareNeed::Sleep);
  CHECK(view.rows.at(1).need == CareNeed::Hunger);
  CHECK_FALSE(view.urgent());
}

TEST_CASE("HP or MP is low below 30% of the maximum") {
  CHECK(dwe::screens::lowPool(299, 1000));
  CHECK_FALSE(dwe::screens::lowPool(300, 1000));
  CHECK_FALSE(dwe::screens::lowPool(0, 0));
}

TEST_CASE("an item answers the needs its effect meets") {
  dwe::game::inventory::ItemEffect food;
  food.handler = dwe::assets::ItemHandler::Food;
  food.healing.hp = 50;
  CHECK(dwe::screens::careKindsOf(food) == "food hp");
  dwe::game::inventory::ItemEffect ether;
  ether.healing.mp = 500;
  CHECK(dwe::screens::careKindsOf(ether) == "mp");
  dwe::game::inventory::ItemEffect medicine;
  medicine.medicine = dwe::game::inventory::Medicine{};
  CHECK(dwe::screens::careKindsOf(medicine) == "medicine");
  CHECK(dwe::screens::careKindsOf(dwe::game::inventory::ItemEffect{}).empty());
  CHECK(dwe::screens::careFilterOf(CareNeed::Hunger) == "food");
  CHECK(dwe::screens::careFilterOf(CareNeed::Injured) == "medicine");
  CHECK(dwe::screens::careFilterOf(CareNeed::LowMp) == "mp");
  CHECK(dwe::screens::careFilterOf(CareNeed::Toilet).empty());
}

TEST_CASE("the care menu's settings name each row's need, filter and urgency") {
  auto partner = healthy();
  partner.conditions.set(Condition::Injured);
  partner.currentHp = 100;
  const auto settings = dwe::screens::settingsOf(dwe::screens::careMenuViewOf(partner, Hour));
  CHECK(*careValue(settings, "hud.care.count") == dwe::ui::UiValue{2.0});
  CHECK(*careValue(settings, "hud.care.urgent") == dwe::ui::UiValue{true});
  CHECK(*careValue(settings, "hud.care.0.need") == dwe::ui::UiValue{std::string{"low_hp"}});
  CHECK(*careValue(settings, "hud.care.0.filter") == dwe::ui::UiValue{std::string{"hp"}});
  CHECK(*careValue(settings, "hud.care.1.need") == dwe::ui::UiValue{std::string{"injured"}});
  CHECK(*careValue(settings, "hud.care.1.urgent") == dwe::ui::UiValue{false});
}

TEST_CASE("the toilet's row spends the bag's portable toilet, and no other row does") {
  using namespace dwe::game::inventory::testing;
  auto inventory = originalInventory();
  const auto& items = dwe::game::inventory::testing::fixtureItems();
  const auto effects = fixtureItemEffects(dwe::game::inventory::testing::originalRules());
  CHECK_FALSE(dwe::screens::toiletItemOf(inventory, items, effects).has_value());
  inventory.add(handleOf(Tonic), 1);
  inventory.add(handleOf(Toilet), 2);
  const auto toilet = dwe::screens::toiletItemOf(inventory, items, effects);
  REQUIRE(toilet.has_value());
  CHECK(toilet->slot == 1);
  CHECK(toilet->count == 2);
  CHECK_FALSE(toilet->nameKey.empty());

  auto partner = healthy();
  partner.conditions.set(Condition::NeedsToilet);
  partner.conditions.set(Condition::Tired);
  partner.needDeadlines.set(Condition::NeedsToilet, Hour / 2);
  const auto view = dwe::screens::careMenuViewOf(partner, Hour, toilet);
  REQUIRE(view.rows.size() == 2);
  CHECK(view.rows.at(0).item == toilet);
  CHECK_FALSE(view.rows.at(1).item.has_value());
  const auto settings = dwe::screens::settingsOf(view);
  CHECK(*careValue(settings, "hud.care.0.slot") == dwe::ui::UiValue{1.0});
  CHECK(*careValue(settings, "hud.care.0.item") == dwe::ui::UiValue{toilet->nameKey});
  CHECK(*careValue(settings, "hud.care.0.item_count") == dwe::ui::UiValue{2.0});
  CHECK(*careValue(settings, "hud.care.1.slot") == dwe::ui::UiValue{-1.0});
}

TEST_CASE("the field HUD raises the low HP, low MP and scold alerts for a living partner") {
  const dwe::ruleset::GameTime time{.year = 0, .day = 0, .hour = 8, .minute = 0};
  auto partner = healthy();
  CHECK(dwe::screens::fieldHudViewOf(time, partner, true).alerts ==
        std::array<bool, dwe::screens::AlertCount>{false, false, false});
  partner.currentHp = 10;
  partner.currentMp = 10;
  partner.scoldCounts = true;
  const auto view = dwe::screens::fieldHudViewOf(time, partner, true);
  CHECK(view.alerts == std::array<bool, dwe::screens::AlertCount>{true, true, true});
  CHECK(*careValue(dwe::screens::settingsOf(view), "hud.alert.2.active") == dwe::ui::UiValue{true});
  CHECK(*careValue(dwe::screens::fieldHudLabelSettings(), "hud.alert.0.label") ==
        dwe::ui::UiValue{std::string{"hud.alert.low_hp"}});
  partner.alive = false;
  CHECK(dwe::screens::fieldHudViewOf(time, partner, true).alerts ==
        std::array<bool, dwe::screens::AlertCount>{false, false, false});
}
