#include "routes/GameplayRoutes.hpp"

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

} // namespace dwe::app
