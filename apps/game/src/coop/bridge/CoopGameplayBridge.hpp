#pragma once

#include <dwe/game/coop/sync_watch.hpp>

#include <cstddef>
#include <deque>
#include <vector>

#include "coop/bridge/CoopBattleLink.hpp"
#include "coop/bridge/CoopHostView.hpp"
#include "coop/lobby/CoopCommands.hpp"

namespace dwe::app {

// The messages a bridge's poll left for the parts of the play that read them, each in its own
// queue, and what reached it of the other's numbered command stream (#359).
struct CoopBridgeInbox {
  std::deque<game::coop::Message> battles;
  std::deque<game::coop::Message> trades;
  std::deque<game::coop::Message> duels;
  std::vector<game::coop::Message> world;
  std::vector<game::coop::Message> sync;
  std::vector<game::coop::Message> training;
  std::vector<game::coop::Message> events;
  std::size_t ignored = 0;
  game::coop::SequenceWatch commandWatch;
};

// App-layer seam between a link in play and the game: it routes each message to the queue of the
// part that reads it and drops the rest (ignored()); the host's world it shows is hostView().

class CoopGameplayBridge final : public CoopBattleLink {
public:
  CoopGameplayBridge(game::coop::CoopLink& link, NetworkFieldController& remoteController)
      : link_{&link}, remoteController_{&remoteController} {}

  void poll(net::Millis now);
  [[nodiscard]] core::Result<void> sendLocalField(const PlayerCommands& commands);
  [[nodiscard]] core::Result<void> sendHostSnapshot(const game::coop::Snapshot& snapshot);
  // This side's own player state, sent unreliably (only the newest matters).
  [[nodiscard]] core::Result<void> send(const game::coop::Message& message);
  // Messages valid on the link that no part of the play reads (a lobby's ready, a save chunk):
  // dropped, so a peer that keeps sending them cannot grow a queue nobody drains.
  [[nodiscard]] std::size_t ignored() const { return inbox_.ignored; }
  // The co-op battles' messages (coop_battles.hpp), in their own queue, and sending one.
  [[nodiscard]] std::optional<game::coop::Message> receiveBattle() override;
  [[nodiscard]] core::Result<void> sendBattle(game::coop::Message message) override;
  // The item trades' messages (coop_trades.hpp), in their own queue; they are sent with send.
  [[nodiscard]] std::optional<game::coop::Message> receiveTrade();
  // The friendly duels' messages (coop_duels.hpp), in their own queue; sent with send.
  [[nodiscard]] std::optional<game::coop::Message> receiveDuel();
  // The shared world's messages received since the last call, in order: the guests' states and
  // world asks on the host; the host's corrections, rosters, world changes and syncs and ground
  // items on a guest (#353, #354, #355, #357).
  [[nodiscard]] std::vector<game::coop::Message> takeWorldMessages();
  // The sync diagnostics' messages (#359): the host's SyncWatch on a guest, a guest's SyncReport
  // on the host, in order.
  [[nodiscard]] std::vector<game::coop::Message> takeSyncMessages();
  // The world's clock and who trains (#365, coop_training.hpp): the host's clock and everyone's
  // training on a guest, a guest's own training on the host, in order.
  [[nodiscard]] std::vector<game::coop::Message> takeTrainingMessages();
  // Everyone's on a guest, a guest's own on the host (coop_events.hpp).
  [[nodiscard]] std::vector<game::coop::Message> takeEventMessages();
  // A guest's commands that reached the host, by sequence (#359).
  [[nodiscard]] const game::coop::SequenceWatch& commandWatch() const {
    return inbox_.commandWatch;
  }
  // The host's snapshots, the others on a guest's map and its lead's NPCs, smoothed for a frame.
  [[nodiscard]] const CoopHostView& hostView() const { return hostView_; }

private:
  game::coop::CoopLink* link_;
  NetworkFieldController* remoteController_;
  CoopBridgeInbox inbox_;
  CoopHostView hostView_;
};

} // namespace dwe::app
