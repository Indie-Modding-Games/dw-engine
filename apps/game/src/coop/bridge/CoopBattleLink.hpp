#pragma once

#include <CoopProtocol.hpp>
#include <dwe/core/error.hpp>

#include <optional>

#include "coop/bridge/CoopPeerSet.hpp"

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

} // namespace dwe::app
