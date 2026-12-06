#include <Battle.hpp>
#include <BattleControls.hpp>

#include <cstdint>
#include <vector>

#include "core/BattleCore.hpp"

namespace dwe::game::battle {

template <class Part>
BattleCore& BattlePart<Part>::core() {
  return *static_cast<Battle&>(static_cast<Part&>(*this)).core_;
}

template <class Part>
const BattleCore& BattlePart<Part>::core() const {
  return *static_cast<const Battle&>(static_cast<const Part&>(*this)).core_;
}

template class BattlePart<BattleCommands>;
template class BattlePart<BattleBag>;
template class BattlePart<BattleInterventions>;
template class BattlePart<BattleSurroundings>;

const std::vector<Command>& BattleCommands::menu() const {
  return core().state.commands.menu;
}

const std::vector<Command>& BattleCommands::menuOf(FighterId side) const {
  return core().state.commandsOf(side).menu;
}

void BattleBag::movePlayer(Point point) {
  core().state.tamer = point;
}

bool BattleBag::bagOpen() const {
  return core().state.bagOpen;
}

bool BattleBag::itemInFlight() const {
  return core().state.thrownItem.has_value();
}

const std::vector<AllyResult>& BattleInterventions::allyResults() const {
  return core().allyResults;
}

const ScalingFactors& BattleInterventions::scaling() const {
  return core().scaling;
}

void BattleSurroundings::useOriginalRolls(std::uint32_t state) {
  core().random = ruleset::Random::original(state);
  core().originalRolls = true;
}

ruleset::Random* BattleSurroundings::originalRolls() {
  return core().originalRolls ? &core().random : nullptr;
}

HitParticles& BattleSurroundings::hitParticles() {
  return core().hitParticles;
}

const HitParticles& BattleSurroundings::hitParticles() const {
  return core().hitParticles;
}

ruleset::Random& BattleSurroundings::particleRolls() {
  return core().originalRolls ? core().random : core().hitParticles.ownRolls();
}

std::uint64_t BattleSurroundings::rollState() const {
  return core().random.state();
}

void BattleSurroundings::setGround(const BattleGround* ground) {
  core().ground = ground;
}

void BattleSurroundings::setFlights(const AttackFlights* flights) {
  core().flights = flights;
}

const BattleRules& BattleSurroundings::rules() const {
  return *core().rules;
}

const MoveCatalog& BattleSurroundings::moves() const {
  return *core().moves;
}

const StatusVisuals& BattleSurroundings::statusVisuals() const {
  return core().statusVisuals;
}

} // namespace dwe::game::battle
