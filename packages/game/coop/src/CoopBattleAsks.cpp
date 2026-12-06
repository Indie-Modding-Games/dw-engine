#include <CoopBattleAsks.hpp>

#include <utility>

namespace dwe::game::coop {

BattleAsk BattleAsks::ask(std::string mapId, std::vector<std::int16_t> enemyNpcs, bool fixedFight,
                          bool predefined, BattleFighterProfile fighter) {
  const std::uint32_t number = nextAsk_++;
  if (nextAsk_ == 0) {
    nextAsk_ = 1;
  }
  pending_ = number;
  return {.ask = number,
          .mapId = std::move(mapId),
          .enemyNpcs = std::move(enemyNpcs),
          .fixedFight = fixedFight,
          .predefined = predefined,
          .fighter = std::move(fighter)};
}

void BattleAsks::receive(const BattleRefused& refused) {
  if (!pending_ || *pending_ != refused.ask) {
    return;
  }
  pending_.reset();
  refused_ = refused;
}

std::optional<BattleRefused> BattleAsks::takeRefused() {
  return std::exchange(refused_, std::nullopt);
}

std::optional<BattleOffer> BattleAsks::offer(bool available, BattleFighterProfile fighter,
                                             bool partnerDying) {
  BattleOffer next{
      .available = available, .fighter = std::move(fighter), .partnerDying = partnerDying};
  if (offered_ && *offered_ == next) {
    return std::nullopt;
  }
  offered_ = next;
  return next;
}

void BattleAsks::answered(std::uint32_t ask) {
  if (pending_ && *pending_ == ask) {
    pending_.reset();
  }
}

std::optional<std::uint32_t> BattleAsks::dropAsks() {
  offered_.reset();
  refused_.reset();
  return std::exchange(pending_, std::nullopt);
}

} // namespace dwe::game::coop
