#include "flow/title/TitleOptions.hpp"

#include <CoreLog.hpp>

#include <span>
#include <variant>

namespace dwe::app {

void publishGameToggles(ui::UiFrame& ui, const UserSettings& settings) {
  for (const std::span<const GameToggle> toggles :
       {std::span<const GameToggle>{GameToggles}, std::span<const GameToggle>{UiToggles}}) {
    for (const GameToggle& toggle : toggles) {
      ui.setSetting(contract::optionName(toggle.option),
                    settingIn(settings, toggle.saved).value_or(toggle.fallback));
    }
  }
}

void changeToggle(const GameToggle& toggle, const ui::UiValue& value, ui::UiFrame& ui,
                  UserConfig& config) {
  std::optional<bool>& saved = settingIn(config.settings, toggle.saved);
  if (const bool* on = std::get_if<bool>(&value)) {
    saved = *on;
    config.save();
    core::logInfo("game: {} = {}", contract::optionName(toggle.option), *on);
  }
  ui.setSetting(contract::optionName(toggle.option), saved.value_or(toggle.fallback));
}

} // namespace dwe::app
