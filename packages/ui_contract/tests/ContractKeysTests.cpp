#include <DweUiBackend.hpp>
#include <UiContractKeys.hpp>
#include <UiContractScreens.hpp>
#include <UiContractStore.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "ContractEntry.hpp"

namespace dwe::contract {

TEST_CASE("a name with an <id> of a closed set has a key and comes back from it") {
  const ui::ContractKeys keys{&dwe_ui_contract_table};
  const std::optional<dwe_ui_key> slot = keys.key(DWE_UI_K_SETTING, "bag.slot.2.count");
  REQUIRE(slot.has_value());
  CHECK(slot->entry == entryOf(EntryId::SettingBagSlotNId));
  CHECK(slot->index[0] == 2);
  CHECK(keys.name(*slot) == "bag.slot.2.count");
  const std::optional<dwe_ui_key> detail =
      keys.key(DWE_UI_K_SETTING, "player.chart.detail.colors.3.1");
  REQUIRE(detail.has_value());
  CHECK(keys.name(*detail) == "player.chart.detail.colors.3.1");
  CHECK(keys.name(*keys.key(DWE_UI_K_SETTING, "player.tool.0.gauge_full")) ==
        "player.tool.0.gauge_full");
  CHECK_FALSE(keys.key(DWE_UI_K_SETTING, "bag.slot.2.not_a_field").has_value());
}

TEST_CASE("a placeholder of any name takes the ids its index names, or a number") {
  const ui::ContractKeys keys{&dwe_ui_contract_table};
  for (const std::string_view name :
       {"options.locked.battle_system", "tamer_look.part.hairstyle", "software_notice.driver",
        "poop_care.achievement.2.reward.1.count", "player.chart.3.palette"}) {
    const std::optional<dwe_ui_key> found = keys.key(DWE_UI_K_SETTING, name);
    REQUIRE_MESSAGE(found.has_value(), name);
    CHECK(keys.name(*found) == name);
  }
}

TEST_CASE("the host adds an open set's ids as names use them, and a backend reads them") {
  ui::ContractKeys host = ui::ContractKeys::interning(&dwe_ui_contract_table);
  REQUIRE(host.table() != &dwe_ui_contract_table);
  CHECK(host.table()->hash == dwe_ui_contract_table.hash);
  CHECK_FALSE(host.key(DWE_UI_K_SETTING, "evoreq.partner.hatchling").has_value());
  const std::optional<dwe_ui_key> first =
      host.internedKey(DWE_UI_K_SETTING, "evoreq.partner.hatchling");
  const std::optional<dwe_ui_key> second = host.internedKey(DWE_UI_K_SETTING, "evoreq.req.sprout");
  REQUIRE(first.has_value());
  REQUIRE(second.has_value());
  CHECK(first->index[0] == 0);
  CHECK(second->index[0] == 1);
  CHECK(host.internedKey(DWE_UI_K_SETTING, "evoreq.req.hatchling")->index[0] == 0);

  const ui::ContractKeys backend{host.table()};
  CHECK(backend.name(*second) == "evoreq.req.sprout");
  CHECK(backend.key(DWE_UI_K_SETTING, "evoreq.partner.sprout") ==
        std::optional{dwe_ui_key{.entry = first->entry, .index = {1, 0, 0}}});
  CHECK_FALSE(backend.key(DWE_UI_K_SETTING, "evoreq.partner.unknown").has_value());
  CHECK(ui::ContractKeys{&dwe_ui_contract_table}.name(*first).empty());
}

TEST_CASE("an option is found as the setting documents read and the command they send") {
  const ui::ContractKeys keys{&dwe_ui_contract_table};
  const std::optional<dwe_ui_key> option = keys.key(DWE_UI_K_OPTION, "digital_time");
  REQUIRE(option.has_value());
  CHECK(keys.key(DWE_UI_K_SETTING, "digital_time")->entry == option->entry);
  CHECK(keys.key(DWE_UI_K_COMMAND, "digital_time")->entry == option->entry);
  CHECK_FALSE(keys.key(DWE_UI_K_REPORT, "digital_time").has_value());
}

TEST_CASE("a screen is found by its contract name and by the one the game knows it by") {
  ui::ContractScreens screens{&dwe_ui_contract_table};
  CHECK(screens.index("panel_home") == std::optional{std::uint32_t{DWE_UI_SCREEN_PANEL_HOME}});
  CHECK_FALSE(screens.index("home").has_value());
  screens.addName("home", "panel_home");
  screens.addName("lost", "no_such_screen");
  CHECK(screens.index("home") == screens.index("panel_home"));
  CHECK(screens.name(*screens.index("home")) == "panel_home");
  CHECK_FALSE(screens.index("lost").has_value());
}

TEST_CASE("the store answers a setting for the entry of any screen that names it") {
  ui::ContractStore store{ui::ContractKeys::interning(&dwe_ui_contract_table)};
  CHECK(store.setSetting("care_menu", ui::UiValue{true}) == ui::SettingChange::Keyed);
  CHECK(store.setSetting("care_menu", ui::UiValue{true}) == ui::SettingChange::None);
  std::size_t asked = 0;
  for (const dwe_ui_entry_desc& entry :
       std::span{dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count}) {
    if (std::string_view{entry.name} != "care_menu") {
      continue;
    }
    ++asked;
    dwe_ui_value value{};
    REQUIRE(store.answer({.entry = entry.entry, .index = {0, 0, 0}}, value));
    CHECK(ui::uiValueOf(value) == ui::UiValue{true});
  }
  CHECK(asked > 1);
}

TEST_CASE("the store keeps a setting the contract does not name, apart from the keyed ones") {
  ui::ContractStore store{ui::ContractKeys::interning(&dwe_ui_contract_table)};
  CHECK(store.setSetting("probe.unnamed", ui::UiValue{2.0}) == ui::SettingChange::Named);
  CHECK(store.setSetting("probe.unnamed", ui::UiValue{2.0}) == ui::SettingChange::None);
  CHECK(store.setting("probe.unnamed") == ui::UiValue{2.0});
  CHECK(store.takeChanged().empty());
}

} // namespace dwe::contract
