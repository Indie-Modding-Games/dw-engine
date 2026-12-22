#include <TestSupportUiPacks.hpp>
#include <UiAddon.hpp>
#include <UiContractScreens.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <filesystem>
#include <ranges>
#include <set>
#include <string>

#include "UiContractFiles.hpp"
#include "core/ui/ScreenAliases.hpp"

namespace dwe::app {

TEST_CASE("every screen the interface shows has one of its own in the contract") {
  const std::filesystem::path manifest =
      std::filesystem::path{test_support::classicUiPack()} / "ui" / "addon.yaml";
  const auto shown = ui::parseUiAddon(ui_contract_files::readText(manifest), "default");
  REQUIRE_MESSAGE(shown.has_value(), shown.error().message);
  ui::ContractScreens screens{&dwe_ui_contract_table};
  for (const ui::UiScreenAlias& alias : ScreenAliases) {
    CHECK_MESSAGE(shown->screens.contains(alias.screen), alias.screen);
    screens.addName(alias.screen, alias.contract);
  }
  std::set<std::uint32_t> taken;
  for (const std::string& name : shown->screens | std::views::keys) {
    const auto screen = screens.index(name);
    CHECK_MESSAGE(screen.has_value(), name);
    CHECK_MESSAGE(taken.insert(screen.value_or(0)).second, name);
  }
}

} // namespace dwe::app
