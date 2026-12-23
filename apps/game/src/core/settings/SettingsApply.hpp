#pragma once

#include <CommandRouter.hpp>
#include <CoreError.hpp>
#include <Ui.hpp>

#include <optional>
#include <string_view>

#include "core/settings/BattleRewardOptions.hpp"
#include "core/settings/CoopOptions.hpp"
#include "core/settings/DrawnStyleOptions.hpp"
#include "core/settings/GameRuleOptions.hpp"
#include "core/settings/SceneOptions.hpp"
#include "core/settings/SoundOptions.hpp"
#include "flow/title/TitleOptions.hpp"

namespace dwe::audio {
class Audio;
} // namespace dwe::audio

namespace dwe::app {

class CoopScreen;
class MouseSteering;
class SessionFeatures;

// The game's options from the title's options page or the game's, applied at once to the game
// being played (if any), kept in the settings and published back to the UI. Its groups are option
// controllers: the scene's, the sound's, the rules', the co-op's and the UI's own toggles for the
// whole run, and the toggles only a game applies while none runs.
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
  // Puts the groups' routes on the composition's option router, the title's toggles as the ones
  // a game takes out while it runs.
  core::Result<void> addRoutes(routing::CommandRouter& options, SessionFeatures& session);

  [[nodiscard]] GraphicsChanger& graphics() { return scene_.graphics(); }
  [[nodiscard]] BattleSpeedChanger& battleSpeed() { return rules_.battleSpeed(); }
  [[nodiscard]] const GameSpeedChanger& gameSpeed() const { return rules_.gameSpeed(); }
  [[nodiscard]] const WalkControlChanger& walkControl() const { return scene_.walkControl(); }
  void changeShopJobMode(std::string_view mode) { rules_.changeShopJobMode(mode); }
  void changeHdScenery(const ui::UiValue& value) { scene_.changeHdScenery(value); }
  void changeBattleSpeed(const ui::UiValue& value) { rules_.changeBattleSpeed(value); }
  void changeNeedBubbleStyle(const ui::UiValue& value) { drawn_.needBubble.change(value); }
  void showBattleFast() { rules_.showBattleFast(); }

private:
  SceneOptions scene_;
  SoundOptions sound_;
  GameRuleOptions rules_;
  BattleRewardOptions rewards_;
  DrawnStyleOptions drawn_;
  CoopOptions coop_;
  UiToggleOptions uiToggles_;
  TitleToggleOptions titleToggles_;
};

} // namespace dwe::app
