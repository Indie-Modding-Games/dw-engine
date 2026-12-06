#include "core/settings/CoopOptions.hpp"

#include <string>

#include "coop/lobby/CoopScreen.hpp"
#include "flow/title/TitleOptions.hpp"
#include "rule_options.hpp"

namespace dwe::app {

void CoopOptions::publish() {
  context_.ui.setSetting(
      CoopDifficultySetting,
      std::string{coopLevelName(coopLevelOf(context_.config.settings.online.coopDifficulty))});
}

void CoopOptions::coopOpenToJoin(const ui::UiValue& value) {
  if (const bool* open = std::get_if<bool>(&value)) {
    context_.config.settings.online.coopOpenToJoin = *open;
    lobby_.options().setOpenToJoin(*open);
    context_.config.save();
  }
  context_.ui.setSetting(CoopOpenToJoinSetting,
                         context_.config.settings.online.coopOpenToJoin.value_or(true));
}

void CoopOptions::coopRoam(const ui::UiValue& value) {
  if (const std::string* name = textOf(value);
      name != nullptr && (*name == CoopRoamTogether || *name == CoopRoamFree)) {
    context_.config.settings.online.coopRoam = *name;
    lobby_.options().setCoopRoam(coopRoamOf(*name));
    context_.config.save();
  }
  context_.ui.setSetting(CoopRoamSetting,
                         std::string{coopRoamName(coopRoamOf(
                             context_.config.settings.online.coopRoam.value_or(std::string{})))});
}

void CoopOptions::coopDifficulty(const ui::UiValue& value) {
  UserSettings& settings = context_.config.settings;
  if (const std::string* level = textOf(value);
      level != nullptr && (*level == CoopDifficultyOff || *level == CoopDifficultyStandard ||
                           *level == CoopDifficultyHard)) {
    settings.online.coopDifficulty = *level;
    lobby_.options().setCoopDifficulty(
        coopDifficultyOf(coopLevelOf(settings.online.coopDifficulty)));
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(CoopDifficultySetting,
                         std::string{coopLevelName(coopLevelOf(settings.online.coopDifficulty))});
}

} // namespace dwe::app
