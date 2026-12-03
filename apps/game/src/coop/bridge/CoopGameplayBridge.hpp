#pragma once

#include <dwe/game/coop/sync_watch.hpp>

#include <cstddef>
#include <deque>

#include "coop/bridge/CoopBattleLink.hpp"
#include "coop/lobby/CoopCommands.hpp"
#include "coop/roam/CoopMapPlayers.hpp"
#include "coop/snapshot/CoopSnapshotInterpolation.hpp"

namespace dwe::app {

// App-layer seam between a link in play and the game: it routes each message to the queue of the
// part that reads it and drops the rest (ignored()).

class CoopGameplayBridge final : public CoopBattleLink {
public:
  CoopGameplayBridge(game::coop::CoopLink& link, NetworkFieldController& remoteController)
      : link_{&link}, remoteController_{&remoteController} {}

  void poll(net::Millis now);
  [[nodiscard]] core::Result<void> sendLocalField(const PlayerCommands& commands);
  [[nodiscard]] core::Result<void> sendHostSnapshot(const game::coop::Snapshot& snapshot);
  // Messages valid on the link that no part of the play reads (a lobby's ready, a save chunk):
  // dropped, so a peer that keeps sending them cannot grow a queue nobody drains.
  [[nodiscard]] std::size_t ignored() const { return ignored_; }
  // The co-op battles' messages (coop_battles.hpp), in their own queue, and sending one.
  [[nodiscard]] std::optional<game::coop::Message> receiveBattle() override;
  [[nodiscard]] core::Result<void> sendBattle(game::coop::Message message) override;
  // The item trades' messages (coop_trades.hpp), in their own queue; they are sent with send.
  [[nodiscard]] std::optional<game::coop::Message> receiveTrade();
  // The friendly duels' messages (coop_duels.hpp), in their own queue; sent with send.
  [[nodiscard]] std::optional<game::coop::Message> receiveDuel();
  // The host's snapshots smoothed for a frame drawn at `now` (the poll clock).
  [[nodiscard]] std::optional<PresentedCoopWorld> presentedWorld(net::Millis now) const;
  // Free roam on a guest (#450): the others on this guest's map while the host is elsewhere, as
  // the host relays them (MapPlayers), smoothed for `now`.
  [[nodiscard]] std::optional<PresentedCoopWorld> presentedMapPlayers(net::Millis now) const {
    return mapPlayers_.present(now);
  }
  [[nodiscard]] const std::string& mapPlayersMap() const { return mapPlayers_.mapId(); }
  // Free roam on a guest (#450): the NPCs of this guest's map as its lead's game simulates them
  // (LeadNpcs, relayed by the host), smoothed for `now`; none past LeadQuiet without word.
  static constexpr net::Millis LeadQuiet{1000};
  [[nodiscard]] std::optional<PresentedCoopWorld> presentedLeadNpcs(net::Millis now) const {
    if (!leadHeard_ || now - *leadHeard_ > LeadQuiet) {
      return std::nullopt;
    }
    return leadNpcs_.sample(now);
  }
  // Presence on a guest (for what is shared per map, such as battles): the players the host's
  // newest snapshot shows on `mapId`. The host asks its CoopHostWorld's authority instead.
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const {
    return snapshots_.playersOn(mapId);
  }
  // The shared world's messages received since the last call, in order: the guests' states and
  // world asks on the host; the host's corrections, rosters, world changes and syncs and ground
  // items on a guest (#353, #354, #355, #357).
  [[nodiscard]] std::vector<game::coop::Message> takeWorldMessages();
  // This side's own player state, sent unreliably (only the newest matters).
  [[nodiscard]] core::Result<void> send(const game::coop::Message& message);
  // The sync diagnostics' messages (#359): the host's SyncWatch on a guest, a guest's SyncReport
  // on the host, in order.
  [[nodiscard]] std::vector<game::coop::Message> takeSyncMessages();
  // The world's clock and who trains (#365, coop_training.hpp): the host's clock and everyone's
  // training on a guest, a guest's own training on the host, in order.
  [[nodiscard]] std::vector<game::coop::Message> takeTrainingMessages();
  // Everyone's on a guest, a guest's own on the host (coop_events.hpp).
  [[nodiscard]] std::vector<game::coop::Message> takeEventMessages();
  // What reached this side of the other's numbered streams (#359): the host's snapshots on a
  // guest (by world tick), a guest's commands on the host (by sequence).
  [[nodiscard]] const game::coop::SequenceWatch& snapshotWatch() const { return snapshotWatch_; }
  [[nodiscard]] const game::coop::SequenceWatch& commandWatch() const { return commandWatch_; }
  // How long, at `now` (the poll clock), no snapshot of the host's world came: since the last one,
  // or since this bridge first polled before any. A long quiet on a guest means the host is busy
  // (a long load), and the guest says it waits (CoopHostWait).
  [[nodiscard]] net::Millis worldQuietFor(net::Millis now) const;

private:
  game::coop::CoopLink* link_;
  NetworkFieldController* remoteController_;
  std::deque<game::coop::Message> battles_;
  std::deque<game::coop::Message> trades_;
  std::deque<game::coop::Message> duels_;
  std::size_t ignored_ = 0;
  CoopSnapshotInterpolation snapshots_;
  CoopMapPlayers mapPlayers_;
  CoopSnapshotInterpolation leadNpcs_;
  std::optional<game::coop::PlayerId> leadOf_;
  std::optional<net::Millis> leadHeard_;
  std::vector<game::coop::Message> world_;
  std::vector<game::coop::Message> sync_;
  std::vector<game::coop::Message> training_;
  std::vector<game::coop::Message> events_;
  game::coop::SequenceWatch snapshotWatch_;
  game::coop::SequenceWatch commandWatch_;
  std::optional<net::Millis> firstPolled_;
  std::optional<net::Millis> lastSnapshot_;
};

} // namespace dwe::app
