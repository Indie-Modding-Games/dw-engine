#pragma once

#include <memory>
#include <span>

#include "play/session/PlayController.hpp"
#include "play/session/PlayCoopApi.hpp"
#include "play/session/PlayInputApi.hpp"
#include "play/session/PlayMapApi.hpp"
#include "play/session/PlayPresenter.hpp"
#include "play/session/PlaySettingRoutes.hpp"
#include "play/session/PlaySettings.hpp"
#include "play/session/PlayTick.hpp"
#include "play/session/PlayViews.hpp"

namespace dwe::app {

struct PlayContext;
struct PlayStart;
struct SessionCommands;

// What lives as long as one game (apps/docs/architecture/save-and-load.md, 3.1): the session, the
// field, the battle, the partner's menu and the HUD. It is built whole from a new game or a save
// and torn down whole. Its parts (PlayParts) are read and driven through the facets it inherits;
// its tick, its frame update and its answers to the player are PlayTick, PlayPresenter and
// PlayController.
class PlaySession final : public PlayView,
                          public PlayHolds,
                          public PlayReports,
                          public PlayInputs,
                          public PlayControls,
                          public PlayModes,
                          public PlayCoopWorld,
                          public PlayCoopPresence,
                          public PlayCoopBattles,
                          public PlayCoopItems,
                          public PlayWorldMap {
  // Only create builds a game, which needs make_unique to reach the constructor.
  struct Key {
    explicit Key() = default;
  };

public:
  static core::Result<std::unique_ptr<PlaySession>> create(const PlayContext& services,
                                                           const PlayStart& start);

  PlaySession(const PlaySession&) = delete;
  PlaySession& operator=(const PlaySession&) = delete;
  PlaySession(PlaySession&&) = delete;
  PlaySession& operator=(PlaySession&&) = delete;
  ~PlaySession();
  PlaySession(Key key, std::unique_ptr<PlayParts> parts);

  // One logic tick: the battle, or the field and the game time unless a menu pauses them.
  // `guests`: each co-op guest's field intent on the host (#352), none in a single-player game.
  void tick(const PlayerCommands& commands, std::span<const GuestFieldIntent> guests = {}) {
    tick_.tick(commands, guests);
  }
  // Once per frame after the commands: runs the queued session commands, follows the map changes
  // and publishes the HUD. An autotest hears of map changes and failed saves.
  void update(SessionCommands& commands, Autotest* autotest, FrameStats& stats, double frameSeconds,
              float alpha) {
    presenter_.update(commands, autotest, stats, frameSeconds, alpha);
  }

private:
  std::unique_ptr<PlayParts> owned_;
  PlayTick tick_;
  PlayPresenter presenter_;
  PlayController controller_;
  PlaySettingRoutes settingRoutes_;
};

} // namespace dwe::app
