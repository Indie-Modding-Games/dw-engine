#pragma once

#include <dwe/audio/output.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>
#include <string_view>

#include "core/settings/CoopOptions.hpp"
#include "core/settings/GameRuleOptions.hpp"
#include "core/settings/SceneOptions.hpp"

namespace dwe::app {

class CoopScreen;
class MouseSteering;

// The game's options from the title's options page or the game's, applied at once to the game
// being played (if any), kept in the settings and published back to the UI.
class SettingsApply {
public:
  struct Deps {
    UserConfig& config;
    ui::Ui& ui;
    PlayFlow& flow;
    CoopScreen& lobby;
    MouseSteering& mouse;
    audio::Audio& sound;
  };

  SettingsApply(const Deps& deps, const GraphicsOptions& startGraphics);

  // Publishes every option's state as the run starts.
  // An autotest walks with the device of its route (it reads no settings file).
  void publish(std::optional<bool> routeWalksWithMouse);
  // Takes an option's command; false when it is no option of these.
  bool apply(const ui::UiCommand& command);

  [[nodiscard]] GraphicsChanger& graphics() { return scene_.graphics(); }
  [[nodiscard]] BattleSpeedChanger& battleSpeed() { return rules_.battleSpeed(); }
  [[nodiscard]] const WalkControlChanger& walkControl() const { return scene_.walkControl(); }
  void changeShopJobMode(std::string_view mode) { rules_.changeShopJobMode(mode); }
  void changeHdScenery(const ui::UiValue& value) { scene_.changeHdScenery(value); }
  void changeBattleSpeed(const ui::UiValue& value) { rules_.changeBattleSpeed(value); }
  void showBattleFast() { rules_.showBattleFast(); }

private:
  SceneOptions scene_;
  GameRuleOptions rules_;
  CoopOptions coop_;
};

} // namespace dwe::app
