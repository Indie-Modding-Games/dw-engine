#pragma once

#include <OptionId.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>
#include <vector>

#include "core/settings/UserSettings.hpp"
#include "play/session/PlayChoices.hpp"

namespace dwe::app {

struct PlayParts;

// The settings the game being played applies as the options change them, one route per option
// (core/settings/OptionContext.hpp: runRoute): each keeps the choice in the player's settings,
// saves them and shows it.
class PlaySettingRoutes {
public:
  explicit PlaySettingRoutes(PlayParts& parts) : parts_(parts) {}

  // False for a command no route takes.
  bool apply(const ui::UiCommand& command);

private:
  using Handler = void (PlaySettingRoutes::*)(const ui::UiValue&);
  struct Route {
    contract::OptionId option;
    Handler handler;
  };

  // An on/off setting the UI reads and nothing else in the game.
  template <contract::OptionId Option, std::optional<bool> UserSettings::* Saved>
  void shownFlag(const ui::UiValue& value);
  template <contract::OptionId Option>
  void playOption(const ui::UiValue& value) {
    playing::choosePlayOption(parts_, contract::optionName(Option), value);
  }
  void smoothMotion(const ui::UiValue& value);
  void minimapEnemies(const ui::UiValue& value);
  void minimapItems(const ui::UiValue& value);
  void enemyHpBars(const ui::UiValue& value);
  void continuousMusic(const ui::UiValue& value);
  void bulkTrades(const ui::UiValue& value);
  void rareItems(const ui::UiValue& value);
  void longNames(const ui::UiValue& value);
  void modelCharacters(const ui::UiValue& value);
  void translatedSigns(const ui::UiValue& value);
  void autosave(const ui::UiValue& value);
  void saveNotice(const ui::UiValue& value);
  // Keeps the choice in the player's settings and saves them.
  void keep(std::optional<bool> UserSettings::* saved, bool on);
  [[nodiscard]] static const std::vector<Route>& routes();

  PlayParts& parts_;
};

} // namespace dwe::app
