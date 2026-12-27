#pragma once

#include <TournamentOutlook.hpp>

#include <optional>
#include <string>
#include <vector>

#include "dev/tools/DevMenuFacts.hpp"
#include "dev/tools/DevMenuScreen.hpp"

namespace dwe::app {

struct PlayParts;

// The lists the developer menu picks from in this game: every item, every species with a model
// and the maps the adventure has visited, with their pictures.
[[nodiscard]] DevMenuLists devMenuLists(const PlayParts& parts);

// Keeps the open developer menu's values as the game has them, once per frame after the console's
// commands ran; the cups' outlook is worked out again only when one may have changed it.
class DevMenuFeed {
public:
  explicit DevMenuFeed(PlayParts& parts) : parts_(parts) {}
  void update();

private:
  [[nodiscard]] DevMenuFacts facts();
  void lookAtCups(session::GameSession& session, bool again);

  PlayParts& parts_;
  std::optional<session::TournamentOutlook> outlook_;
  std::vector<DevMenuDay> cups_;
  std::string cupsFor_;
};

} // namespace dwe::app
