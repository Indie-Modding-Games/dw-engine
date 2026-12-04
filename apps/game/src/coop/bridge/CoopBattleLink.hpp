#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <optional>

namespace dwe::app {

// What the co-op battles (coop_battles.hpp) read their messages from and send them through: a
// link's gameplay bridge, or a map lead's battles relayed by the host (coop_lead_battles.hpp).
class CoopBattleLink {
public:
  CoopBattleLink() = default;
  CoopBattleLink(const CoopBattleLink&) = delete;
  CoopBattleLink& operator=(const CoopBattleLink&) = delete;
  virtual ~CoopBattleLink() = default;

  [[nodiscard]] virtual std::optional<game::coop::Message> receiveBattle() = 0;
  [[nodiscard]] virtual core::Result<void> sendBattle(game::coop::Message message) = 0;
};

// The other side of a link the battles go through: each guest's on the game that runs them, that
// game's on a guest.
struct CoopBattlePeer {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  CoopBattleLink* bridge = nullptr;
};

} // namespace dwe::app
