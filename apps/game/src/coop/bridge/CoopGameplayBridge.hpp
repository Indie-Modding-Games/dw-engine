#pragma once

#include <dwe/game/coop/sync_watch.hpp>

#include <array>
#include <cstddef>
#include <deque>
#include <vector>

#include "coop/bridge/CoopBattleLink.hpp"
#include "coop/bridge/CoopHostView.hpp"
#include "coop/lobby/CoopCommands.hpp"

namespace dwe::app {

// The messages a bridge's poll left for the parts of the play that read them, one queue per feature
// of netplay.yaml (game::coop::featureOf), and what reached it of the other's numbered command
// stream (#359).
struct CoopBridgeInbox {
  std::array<std::deque<game::coop::Message>, game::coop::MessageFeatureCount> queues;
  std::size_t ignored = 0;
  game::coop::SequenceWatch commandWatch;
};

// App-layer seam between a link in play and the game: it routes each message to its feature's queue
// by the schema and drops the link's own (ignored()); the host's world it shows is hostView().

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
  // A feature's messages in the order they came (the battles', coop_battles.hpp; the trades';
  // the duels'; the shared world's; the sync diagnostics'; the training clock's; the events'):
  // one at a time, or all of them since the last call.
  [[nodiscard]] std::optional<game::coop::Message> receive(game::coop::MessageFeature feature);
  [[nodiscard]] std::vector<game::coop::Message> drain(game::coop::MessageFeature feature);
  [[nodiscard]] std::optional<game::coop::Message> receiveBattle() override {
    return receive(game::coop::MessageFeature::Battles);
  }
  [[nodiscard]] core::Result<void> sendBattle(game::coop::Message message) override;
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
