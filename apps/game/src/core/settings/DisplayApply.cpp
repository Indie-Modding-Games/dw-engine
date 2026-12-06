#include "core/settings/DisplayApply.hpp"

#include <CommandId.hpp>
#include <CoreLog.hpp>

#include <string>

#include "common.hpp"
#include "core/skins/UiSkinSetting.hpp"

namespace dwe::app {

DisplayApply::DisplayApply(UserConfig& config, PlatformShell& shell, UiShell& ui)
    : ui_{ui}, options_{config, shell, ui} {}

void DisplayApply::previewSkin(const ui::UiValue& skin) {
  core::logInfo("game: command {} = {}", contract::commandName(contract::CommandId::UiSkinPreview),
                ui::valueText(skin));
  if (const std::string* id = std::get_if<std::string>(&skin)) {
    static_cast<void>(ui_.skin().preview(*id));
  }
}

bool DisplayApply::pressMenu() {
  core::logInfo("game: command {} = {}", contract::commandName(contract::CommandId::OpenMenu),
                ui::valueText({}));
  ui_.ui().show(MenuDocument, true);
  return true;
}

} // namespace dwe::app
