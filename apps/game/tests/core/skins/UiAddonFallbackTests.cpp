// A UI addon whose scripts keep failing while it runs gives the game's own UI back, with a notice
// and a load report note (D11, apps/docs/architecture/optional-content.md).

#include <LoadReport.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/test_support/temp_folder.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

#include "UiAddonExamples.hpp"
#include "core/settings/UserSettings.hpp"
#include "core/skins/UiAddonSetting.hpp"

namespace dwe::app {
namespace {

using ui_addon_examples::Installed;

// A whole UI for the pause menu whose script fails each time the menu shows.
std::filesystem::path writeFailingUi(const std::filesystem::path& parent) {
  const std::filesystem::path folder = parent / "crashy";
  std::filesystem::create_directories(folder / "menu");
  std::ofstream{folder / "addon.yaml", std::ios::binary}
      << std::format("id: crashy\nname: Crashy\nversion: 1.0.0\nui_api: \"{}.{}\"\ntype: ui\n"
                     "screens:\n  pause_menu: menu/document\n",
                     ui::CurrentUiApiVersion.major, ui::CurrentUiApiVersion.minor);
  std::ofstream{folder / "menu/document.rml", std::ios::binary}
      << "<rml><head><script>function on_show(document) error('boom') end</script></head>"
         "<body id='body'>crashy</body></rml>";
  return folder;
}

void showPauseMenu(ui::Ui& ui) {
  ui.show("pause_menu");
  ui.update();
  ui.hide("pause_menu");
  ui.update();
}

TEST_CASE("a UI addon whose scripts keep failing gives the game's own UI back, noted") {
  const test_support::TempFolder parent;
  const Installed installed{writeFailingUi(parent.path())};
  auto ui = installed.createUi();
  REQUIRE(ui->loadDocument("pause_menu", *assets::AssetId::parse("ui/pause_menu/document")));
  REQUIRE(ui->loadDocument(UiNoticeDocument, *assets::AssetId::parse("ui/ui_notice/document")));
  UserSettings settings;
  settings.ui.uiAddon = "crashy";
  modules::LoadReport report;
  UiAddonChanger changer{*ui,   settings, std::nullopt, ui::findUiAddons(*installed.files),
                         false, &report};
  changer.start();
  REQUIRE(ui->uiAddon() == "crashy");
  for (std::size_t shown = 1; shown < UiAddonFailuresBeforeFallback; ++shown) {
    showPauseMenu(*ui);
    changer.update(0.0);
  }
  // One failure short: the addon stays on.
  CHECK(ui->uiAddon() == "crashy");
  CHECK(report.notes().empty());
  showPauseMenu(*ui);
  changer.update(0.0);
  CHECK(ui->uiAddon().empty());
  CHECK(ui->setting(UiAddonProblemSetting) == ui::UiValue{std::string{FailingUiAddonKey}});
  CHECK(ui->isVisible(UiNoticeDocument));
  REQUIRE(report.notes().size() == 1);
  CHECK(report.notes().front().reference == modules::Reference::UiAddon);
  CHECK(report.notes().front().what == "crashy");
  // The player's pick stays saved: the addon is tried again on the next run.
  CHECK(settings.ui.uiAddon == std::optional<std::string>{"crashy"});
}

} // namespace
} // namespace dwe::app
