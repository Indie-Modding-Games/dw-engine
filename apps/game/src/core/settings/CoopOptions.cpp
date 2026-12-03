#include "core/settings/CoopOptions.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

#include "coop/lobby/CoopScreen.hpp"
#include "rule_options.hpp"
#include "title_options.hpp"

namespace dwe::app {

void CoopOptions::publish() {
  context_.ui.setSetting(
      CoopDifficultySetting,
      std::string{coopLevelName(coopLevelOf(context_.config.settings.coopDifficulty))});
}

bool CoopOptions::apply(const ui::UiCommand& command) {
  using Handler = void (CoopOptions::*)(const ui::UiValue&);
  static constexpr std::array<std::pair<std::string_view, Handler>, 3> Routes{{
      {CoopOpenToJoinSetting, &CoopOptions::coopOpenToJoin},
      {CoopRoamSetting, &CoopOptions::coopRoam},
      {CoopDifficultySetting, &CoopOptions::coopDifficulty},
  }};
  const auto route =
      std::ranges::find(Routes, command.name, &std::pair<std::string_view, Handler>::first);
  if (route == Routes.end()) {
    return false;
  }
  (this->*route->second)(command.value);
  return true;
}

void CoopOptions::coopOpenToJoin(const ui::UiValue& value) {
  if (const bool* open = std::get_if<bool>(&value)) {
    context_.config.settings.coopOpenToJoin = *open;
    lobby_.options().setOpenToJoin(*open);
    context_.config.save();
  }
  context_.ui.setSetting(CoopOpenToJoinSetting,
                         context_.config.settings.coopOpenToJoin.value_or(true));
}

void CoopOptions::coopRoam(const ui::UiValue& value) {
  if (const std::string* name = textOf(value);
      name != nullptr && (*name == CoopRoamTogether || *name == CoopRoamFree)) {
    context_.config.settings.coopRoam = *name;
    lobby_.options().setCoopRoam(coopRoamOf(*name));
    context_.config.save();
  }
  context_.ui.setSetting(
      CoopRoamSetting, std::string{coopRoamName(
                           coopRoamOf(context_.config.settings.coopRoam.value_or(std::string{})))});
}

void CoopOptions::coopDifficulty(const ui::UiValue& value) {
  UserSettings& settings = context_.config.settings;
  if (const std::string* level = textOf(value);
      level != nullptr && (*level == CoopDifficultyOff || *level == CoopDifficultyStandard ||
                           *level == CoopDifficultyHard)) {
    settings.coopDifficulty = *level;
    lobby_.options().setCoopDifficulty(coopDifficultyOf(coopLevelOf(settings.coopDifficulty)));
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(CoopDifficultySetting,
                         std::string{coopLevelName(coopLevelOf(settings.coopDifficulty))});
}

} // namespace dwe::app
