#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "coop/battle_view/CoopLeadBattles.hpp"
#include "coop/battles/CoopBattleEvents.hpp"
#include "net/CoopContext.hpp"
#include "player_registry.hpp"
#include "routes/CommandPort.hpp"

namespace dwe::app {

// What the co-op game shares around the game's own tick: the guests' moves into the host's field
// before it, and after it the world, the clock, the events, the battles, the trades, the duels
// and the host's snapshots.
class CoopPlaySync final : public CommandPort {
public:
  explicit CoopPlaySync(CoopContext& context) : ctx_{context} {}

  // The guests' moves this tick (on the host), after this player's own went out (on a guest).
  [[nodiscard]] std::vector<GuestFieldIntent>
  before(PlaySession* play, const PlayerCommands& commands, std::uint64_t ticksRun);
  void after(PlaySession* play, std::uint64_t ticksRun);
  // The buttons the shared battles, trades and duels take this tick.
  void press(const input::InputState& input, PlaySession& play);
  // The followed battle's, the trades' and the duels' commands while a game plays: each goes to
  // the part whose routes take it.
  [[nodiscard]] bool takes(contract::CommandId id) const override;
  void act(contract::CommandId id, const ui::UiValue& value) override;
  // The battles' events (CoopBattleEvents.hpp), drained after the battles' tick.
  void onEvent(const CoopBattleNoticed& noticed);
  void onEvent(const CoopEnemiesRanHere& ran);

private:
  [[nodiscard]] std::function<CoopPeerLabel(game::coop::PlayerId)> labelFn() const;
  void share(PlaySession* play, std::uint64_t ticksRun);
  void syncWorld(PlaySession* play, std::uint64_t ticksRun);
  void shareEvents(PlaySession* play);
  CoopLeadBattles::Part leadBattles(PlaySession* play, const std::string& coopMap,
                                    std::vector<game::coop::PlayerId>& coopHere);
  void shareBattles(PlaySession* play);
  void shareTrades(PlaySession* play);
  void sendSnapshot(PlaySession* play, std::uint64_t ticksRun);
  void relayMapPlayers();

  CoopContext& ctx_;
  // Whether a bridge is up and the room connected this tick.
  bool linked_ = false;
};

} // namespace dwe::app
