#pragma once

#include <utility>
#include <vector>

#include "net/CoopContext.hpp"

namespace dwe::app {

// The co-op game as the frame draws it: the others' bodies and partners as the bridge presents
// them, the tags over their heads, where the others are and the island map's players.
class CoopPresent {
public:
  explicit CoopPresent(CoopContext& context) : ctx_{context} {}

  void beforeUpdate(PlaySession* play);
  void afterUpdate(PlaySession* play);
  void noGame();
  // The notices last the game's time, the ticks that ran: a stall or the control channel's pause
  // does not eat them.
  void advance(double seconds) { ctx_.hud.advance(seconds); }

private:
  [[nodiscard]] std::vector<std::pair<game::coop::PlayerId, CoopPeerLabel>> others() const;
  void showTags(PlaySession* play);
  void showAway(PlaySession* play);

  CoopContext& ctx_;
};

} // namespace dwe::app
