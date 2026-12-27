#pragma once

#include <Battle.hpp>
#include <CoopBattle.hpp>
#include <CoopMapLead.hpp>
#include <CoopProtocol.hpp>
#include <EventBus.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "coop/battles/BattleRole.hpp"
#include "coop/battles/HostBattleState.hpp"

namespace dwe::app {

// The battles this game runs for the session (coop-combat.md): the host's, a map lead's, or a
// game alone (no links; the bookkeeping still runs so a battle the guests left ends cleanly). It
// answers every guest's asks (BattleReferee), tells the guests of every battle that begins, sends
// each its own frames and its end, and applies each guest's actions. The enemies scale by the
// partners that fight and the players who help (coop-difficulty.md).
class HostBattles {
public:
  // `events` hears of the battles it ran here (CoopEnemiesRanHere).
  explicit HostBattles(modules::EventBus& events) { state_.events = &events; }

  // Once per tick after the game's tick.
  void tick(const BattleTick& tick);
  // Whether a partner of a player on this map dies or waits to be reborn: battles wait.
  [[nodiscard]] bool partnersDying(const PlaySession& play,
                                   std::span<const game::coop::PlayerId> here) const;
  // A battle runs or an ask waits.
  [[nodiscard]] bool runsBattle() const {
    return state_.referee.running().has_value() || !state_.referee.waiting().empty();
  }
  // The host in free roam (#450): the wild enemies the guests fight on their own on the maps it is
  // not on; null when the group roams together.
  void setEngagements(game::coop::NpcEngagements* engagements) { state_.engagements = engagements; }
  // The session's co-op difficulty, for a guest that runs its map's battles (#450); the host's own
  // setting when none.
  void setSessionLevel(std::optional<game::battle::CoopLevel> level) {
    state_.sessionLevel = level;
  }
  void setApart(BattlesApart apart);
  // The enemies here that such a player fights: this game's player leaves them be.
  [[nodiscard]] std::vector<std::size_t> enemiesApart(std::string_view mapId) const {
    return state_.apartFights.slotsOn(mapId);
  }
  // Guest `guest`'s link went: its partner fights on alone and nothing is sent back.
  void guestLeft(game::coop::PlayerId guest, PlaySession* play);
  // Friendly duels (coop_duels.hpp; coop-combat.md, "Friendly duels"): starts duel `duel`'s
  // battle with both partners where they stand (false when it cannot), gives it up for a player
  // that left, and tells once how it ended.
  bool startDuel(PlaySession& play, const game::coop::DuelState& duel);
  void concedeDuel(PlaySession& play, game::coop::PlayerId player);
  [[nodiscard]] std::optional<DuelEnded> takeDuelEnded() {
    return std::exchange(state_.duelEnded, std::nullopt);
  }
  void reset();

private:
  HostBattleState state_;
};

} // namespace dwe::app
