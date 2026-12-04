#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/map_lead.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <cstdint>
#include <optional>
#include <span>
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
  // Guest `guest`'s link went: its partner fights on alone and nothing is sent back.
  void guestLeft(game::coop::PlayerId guest, PlaySession* play);
  // The enemies of a battle this game ran for the others, once.
  [[nodiscard]] std::optional<std::vector<std::int16_t>> takeEnemiesRunHere() {
    return std::exchange(state_.ranHere, std::nullopt);
  }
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
