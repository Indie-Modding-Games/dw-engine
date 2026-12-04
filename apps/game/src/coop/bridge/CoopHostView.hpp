#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/coop/sync_watch.hpp>
#include <dwe/net/peer_link.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "coop/roam/CoopMapPlayers.hpp"
#include "coop/snapshot/CoopSnapshotInterpolation.hpp"

namespace dwe::app {

// What a link shows of the host's world (CoopGameplayBridge::hostView): the host's snapshots, the
// others on a guest's map while the host is elsewhere (MapPlayers) and the NPCs of that map as its
// lead simulates them (LeadNpcs), each smoothed for the frame drawn at `now` (the poll clock).
class CoopHostView {
public:
  // Free roam on a guest (#450): the lead's NPCs are dropped past LeadQuiet without word.
  static constexpr net::Millis LeadQuiet{1000};

  // The link polled at `now`: the start of the quiet before the first snapshot.
  void polled(net::Millis now);
  // A Snapshot, MapPlayers or LeadNpcs taken in; false for any other message.
  bool receive(const game::coop::Message& message, net::Millis now);

  [[nodiscard]] std::optional<PresentedCoopWorld> presentedWorld(net::Millis now) const {
    return snapshots_.sample(now);
  }
  // Free roam on a guest (#450): the others on this guest's map as the host relays them.
  [[nodiscard]] std::optional<PresentedCoopWorld> presentedMapPlayers(net::Millis now) const {
    return mapPlayers_.present(now);
  }
  [[nodiscard]] const std::string& mapPlayersMap() const { return mapPlayers_.mapId(); }
  [[nodiscard]] std::optional<PresentedCoopWorld> presentedLeadNpcs(net::Millis now) const;
  // Presence on a guest (for what is shared per map, such as battles): the players the host's
  // newest snapshot shows on `mapId`. The host asks its CoopHostWorld's authority instead.
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const {
    return snapshots_.playersOn(mapId);
  }
  // The host's snapshots that reached this side, by world tick (#359).
  [[nodiscard]] const game::coop::SequenceWatch& snapshotWatch() const { return snapshotWatch_; }
  // How long, at `now`, no snapshot came: since the last one, or since the first poll before
  // any. A long quiet on a guest means the host is busy (a long load), and the guest says it
  // waits (CoopHostWait).
  [[nodiscard]] net::Millis worldQuietFor(net::Millis now) const;

private:
  struct Lead {
    CoopSnapshotInterpolation npcs;
    std::optional<game::coop::PlayerId> lead;
    std::optional<net::Millis> heard;
  };

  void receiveLeadNpcs(const game::coop::LeadNpcs& npcs, net::Millis now);

  CoopSnapshotInterpolation snapshots_;
  CoopMapPlayers mapPlayers_;
  Lead lead_;
  game::coop::SequenceWatch snapshotWatch_;
  std::optional<net::Millis> firstPolled_;
  std::optional<net::Millis> lastSnapshot_;
};

} // namespace dwe::app
