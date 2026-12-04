#include "routes/GameplayRoutes.hpp"

#include <utility>

namespace dwe::app {

core::Result<void> GameplayRoutes::addTo(routing::CommandRouter& router) {
  return router.add(coopLobby_)
      .and_then([&] { return router.add(onlineRooms_); })
      .and_then([&] { return router.add(coopPlay_); })
      .and_then([&] { return router.add(versus_); })
      .and_then([&] { return router.add(battle_); });
}

void GameplayRoutes::bind(const Ports& ports) {
  coopLobby_.bind(ports.coopLobby);
  onlineRooms_.bind(ports.onlineRooms);
  coopPlay_.bind(ports.coopPlay);
  versus_.bind(ports.versus);
  battle_.bind(ports.battle);
  bag_.bind(ports.battleBag);
}

void GameplayRoutes::bindBattle(std::unique_ptr<BattleFightCommands> battle) {
  ownedBattle_ = std::move(battle);
  battle_.bind(ownedBattle_.get());
  bag_.bind(ownedBattle_.get());
}

} // namespace dwe::app
