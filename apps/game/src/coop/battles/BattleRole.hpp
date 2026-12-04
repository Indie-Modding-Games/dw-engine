#pragma once

#include <dwe/core/log.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>

#include "coop/bridge/CoopBattleLink.hpp"
#include "coop/hud/CoopHud.hpp"

namespace dwe::app {

class PlaySession;

// The two parts a game plays in the co-op battles (apps/docs/architecture/coop-combat.md): it
// runs them (HostBattles: the host, a map's lead, or a game alone) or follows the battles another
// game runs (GuestBattles). This is what both share.

// How a player of the session is named on the guest's document.
using CoopBattleLabelOf = std::function<CoopPeerLabel(game::coop::PlayerId)>;

// One tick of the battles: the links they go through (each guest's on the game that runs them,
// that game's on a guest) and the players on this game's map by the session's presence query
// (coopPlayerHere).
struct BattleTick {
  PlaySession& play;
  std::span<const CoopBattlePeer> peers;
  std::span<const game::coop::PlayerId> here;
  std::uint64_t tick = 0;
};

// Where a guest stands when the host's battle begins.
struct BattleWatch {
  bool ownBattle = false;
  bool sameMap = false;
  bool mapChanging = false;
  bool soloBattle = false;
  bool asleep = false;
};
// Whether that guest shows the battle: its own always; another one only on its map, out of its
// own solo battle and awake (#448).
[[nodiscard]] constexpr bool watchesBattle(const BattleWatch& at) {
  return at.ownBattle || (at.sameMap && !at.mapChanging && !at.soloBattle && !at.asleep);
}

// How a friendly duel the host ran ended (no winner: a draw; failed: it never ran).
struct DuelEnded {
  std::uint32_t duel = 0;
  std::optional<game::coop::PlayerId> winner;
  bool failed = false;
};

// Sends a battle message over a link; a link that cannot take it is logged.
inline void sendBattle(CoopBattleLink* link, game::coop::Message message) {
  if (link == nullptr) {
    return;
  }
  if (auto sent = link->sendBattle(std::move(message)); !sent) {
    core::logWarning("coop: could not send a battle message: {}", sent.error().message);
  }
}

} // namespace dwe::app
