#pragma once

#include <CoreMath.hpp>
#include <GameSession.hpp>
#include <StoryScenes.hpp>

#include <filesystem>
#include <optional>
#include <utility>

#include "autotest/AutotestRoute.hpp"

namespace dwe::app {

// How the route starts the game, as the game asks before and while the steps run
// (AutotestStart).
class RouteStart {
public:
  [[nodiscard]] bool startsAtMainMenu() const { return start_.mainMenu; }
  [[nodiscard]] bool startsAtBootScreen() const { return start_.bootScreen; }
  [[nodiscard]] bool asksLanguageFirst() const { return start_.languageFirst; }
  [[nodiscard]] bool asksSkinFirst() const { return start_.skinFirst; }
  [[nodiscard]] bool asksNewGameRules() const { return start_.newGameRules; }
  [[nodiscard]] bool asksNewGameRandomizer() const { return start_.newGameRandomizer; }
  [[nodiscard]] bool asksNewGameScene() const { return start_.newGameScene; }
  [[nodiscard]] bool walksWithMouse() const { return autotestWalksWithMouse(start_, device_); }
  [[nodiscard]] bool playsMovies() const { return start_.movies; }
  [[nodiscard]] std::optional<session::NewGameChain> newGameChain() const {
    return start_.newGameChain;
  }
  [[nodiscard]] const std::optional<session::NewGameChoice>& newGameNames() const {
    return start_.names;
  }
  // Relative paths already made relative to the route's folder.
  [[nodiscard]] const std::optional<std::filesystem::path>& loadSave() const {
    return start_.loadSave;
  }
  [[nodiscard]] const std::optional<std::filesystem::path>& settings() const {
    return start_.settings;
  }

protected:
  RouteStart(AutotestStart start, AutotestDevice device)
      : start_(std::move(start)), device_(device) {}

private:
  AutotestStart start_;
  AutotestDevice device_;
};

} // namespace dwe::app
