#include "routes/GameplayRoutes.hpp"

#include <utility>

#include "card_deck/CardDeckScreen.hpp"
#include "card_duel/CardDuelScreen.hpp"

namespace dwe::app {

GameplayRoutes::GameplayRoutes(ui::Ui* ui)
    : cardDuel_(ui != nullptr ? std::make_unique<CardDuelScreen>(*ui) : nullptr),
      cardDeck_(ui != nullptr ? std::make_unique<CardDeckScreen>(*ui) : nullptr) {}

GameplayRoutes::~GameplayRoutes() = default;

core::Result<void> GameplayRoutes::addTo(routing::CommandRouter& router) {
  if (cardDuel_) {
    if (auto added = router.add(*cardDuel_); !added) {
      return added;
    }
  }
  if (cardDeck_) {
    if (auto added = router.add(*cardDeck_); !added) {
      return added;
    }
  }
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
}

void GameplayRoutes::bindBattle(std::unique_ptr<BattleOrderPort> own, CommandPort* watched) {
  battle_.bind(own.get(), watched);
  ownedBattle_ = std::move(own);
}

} // namespace dwe::app
