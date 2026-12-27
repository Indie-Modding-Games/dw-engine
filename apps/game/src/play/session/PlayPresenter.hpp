#pragma once

#include <DigimonTable.hpp>

#include <cstdint>
#include <vector>

#include "minimap_setting.hpp"
#include "play/session/DevMenuFeed.hpp"
#include "play/session/PlayConsole.hpp"
#include "play/session/SessionCommands.hpp"

namespace dwe::app {

class Autotest;
class FrameStats;
struct PlayParts;

// Once per frame after the commands: runs the queued session commands, follows the map changes
// and publishes the HUD.
class PlayPresenter {
public:
  explicit PlayPresenter(PlayParts& parts) : parts_(parts), console_(parts), devMenu_(parts) {}

  // An autotest hears of map changes and failed saves.
  void update(SessionCommands& commands, Autotest* autotest, FrameStats& stats, double frameSeconds,
              float alpha);

private:
  struct ScreensIdle {
    bool field = false;
    bool guardFactsChanged = false;
  };

  void enterMap(Autotest* autotest, FrameStats& stats);
  [[nodiscard]] std::vector<std::int32_t> recruitedResidents() const;
  ScreensIdle updateScreens(double frameSeconds);
  void continueGymBatch(bool playerIdle, double frameSeconds);
  void showItemEffects();
  bool followPartnerEvents();
  void publishHud(bool fieldIdle, const assets::DigimonTable* species);
  [[nodiscard]] MinimapScene minimapSceneOf(bool fieldRunning) const;
  void showStoryTextbox(const assets::DigimonTable* species);
  void advanceField(double frameSeconds, float alpha);

  PlayParts& parts_;
  PlayConsole console_;
  DevMenuFeed devMenu_;
};

} // namespace dwe::app
