#pragma once

#include <CoopAuthority.hpp>
#include <CoopProtocol.hpp>
#include <PeerLink.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "coop/snapshot/CoopSnapshotInterpolation.hpp"

namespace dwe::app {

// Co-op free roam (#450, coop-free-roam.md §2): the other players on a guest's map while the host
// is not on it, as the host relays their own states (MapPlayers). Each player and its partner play
// on a track of their own, timed by that player's own sequence, a little behind as the host's
// snapshot does; a player in a scene of its own is not drawn.
class CoopMapPlayers {
public:
  // Without word of the map for this long its players are no longer drawn.
  static constexpr net::Millis Quiet{1000};

  void receive(std::string_view mapId, std::span<const game::coop::PlayerState> players,
               net::Millis now);
  // The players of the newest word as a world to present on `mapId`; none past Quiet.
  [[nodiscard]] std::optional<PresentedCoopWorld> present(net::Millis now) const;
  [[nodiscard]] const std::string& mapId() const { return mapId_; }
  void reset();

private:
  struct Shown {
    game::coop::PoseTrack player;
    game::coop::PoseTrack partner;
    std::optional<game::coop::ActionClip> action;
    std::optional<game::coop::ActionClip> partnerAction;
    std::optional<std::int32_t> riding;
    bool hasPartner = false;
    bool away = false;
  };
  std::string mapId_;
  std::map<game::coop::PlayerId, Shown> players_;
  std::optional<net::Millis> heardAt_;
};

} // namespace dwe::app
