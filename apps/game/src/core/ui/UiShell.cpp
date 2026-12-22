#include "core/ui/UiShell.hpp"

#include <Audio.hpp>
#include <CoreLog.hpp>
#include <Platform.hpp>
#include <ScriptAnswers.hpp>
#include <ScriptEngineCode.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UpscaleCache.hpp>

#include <dwe_ui_contract.h>

#include <cstdlib>
#include <span>

#include "autotest/Autotest.hpp"
#include "common.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/ui/ScreenAliases.hpp"
#include "core/ui/SkinCursor.hpp"
#include "core/ui/UiBackends.hpp"
#include "core/ui/UiDocuments.hpp"
#include "dev_assets_banner.hpp"
#include "options.hpp"
#include "player_chart.hpp"

namespace dwe::app {

std::expected<void, int> UiShell::open(const Start& start) {
  platform::Platform& platform = start.platform;
  const UiStage& stage = start.stage;
  auto ui = ui::createUi(
      {
          .files = &stage.files,
          .renderer = stage.renderer,
          .texts = &stage.texts,
          .width = stage.size.width,
          .height = stage.size.height,
          .scale = start.config.display.uiScale,
          .hotReload = start.options.tuning,
          .clock = [&platform] { return platform.nowSeconds(); },
          // The current skin installs its own mouse cursor as the system pointer (so it stays on
          // top of every screen); a skin without a cursor returns the arrow to the system.
          .cursor = skinCursor(platform, "skin cursor"),
          .engineCode = {.scripts = &script::checkEngineScript,
                         .documents = &script::checkEngineDocument},
          .contract = &dwe_ui_contract_table,
          .screenAliases = ScreenAliases,
          .answers = &ui_answers::scriptAnswers,
      },
      ui::chooseBackend(start.backends, startUiBackend(stage.files, start.options.safeUi,
                                                       start.config.settings.ui.uiAddon)));
  if (!ui) {
    core::logError("{}", ui.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  ui_ = std::move(*ui);
  stage.display.uiScale = ui_->scale();
  return {};
}

std::expected<void, int> UiShell::create(const Start& start) {
  if (auto opened = open(start); !opened) {
    return opened;
  }
  const assets::VirtualFileSystem& files = start.stage.files;
  UserConfig& config = start.config;
  // The skin goes on before the documents load, so they are styled once.
  applyStartUiSkin(*ui_, startUiSkin(start.options.uiSkin, config.settings.ui.uiSkin));
  skin_.emplace(*ui_, config.settings, config.file);
  if (auto loaded = loadDocuments(*ui_, files); !loaded) {
    core::logError("game: {}", loaded.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  loadPlayerChart(*ui_, files);
  loadPlayerMedalsAndCards(*ui_, files);
  addons_.emplace(*ui_, config.settings, config.file,
                  withLeftOutArchives(ui::findUiAddons(files), start.stage.leftOutUiAddons),
                  start.options.safeUi, &start.stage.loadReport);
  addons_->start();
  language_.emplace(start.stage.texts, *ui_, config.settings, config.file);
  menuSounds_.emplace(start.sound, files);
  ui_->setSetting(LanguageSetting, start.stage.texts.language());
  // The original look's title screen asks for the language before the "Press Start" screen
  // (title.language_first; an addition, as a remaster's) until the player has chosen one; an
  // autotest only when its route asks.
  ui_->setSetting(LanguageFirstSetting,
                  start.autotest != nullptr
                      ? start.autotest->asksLanguageFirst()
                      : asksLanguage(start.options.language, config.settings.ui.language));
  return {};
}

std::expected<void, int> UiShell::finish(const Start& start) {
  textFont_.emplace(*ui_, start.config.settings, start.config.file);
  if (const auto font = startTextFont(start.options.textFont, start.config.settings.ui.textFont)) {
    ui_->setTextFont(*font);
  }
  ui_->setSetting(ui::TextFontSetting, std::string{ui::textFontName(ui_->textFont())});
  mapChange_.emplace(*ui_);
  ui_->setMenuDocument(MenuDocument);
  if (start.options.devAssets) {
    if (auto shown = showDevAssetsBanner(*ui_); !shown) {
      core::logError("game: {}", shown.error().message);
      return std::unexpected{EXIT_FAILURE};
    }
  }
  loadUserGamepadMappings();
  return {};
}

} // namespace dwe::app
