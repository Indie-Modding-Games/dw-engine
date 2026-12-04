#include "battle/screen/BattleScreen.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "battle/screen/BattleScreenSteps.hpp"

namespace dwe::app {

namespace battle_steps {

bool active(const BattleScreenState& s) {
  return s.fight.battle.has_value() || s.fight.ending || s.leave.exit.has_value() ||
         s.fight.closing;
}

} // namespace battle_steps

core::Result<void> BattleScreen::start(session::BattleRequest request,
                                       std::vector<std::int32_t> enemyNpcs, bool fixedFight) {
  return battle_steps::start(state_, std::move(request), std::move(enemyNpcs), fixedFight);
}

std::vector<std::int32_t> BattleScreen::joiningNpcs(std::int32_t touched, bool fixedFight) {
  return battle_steps::joiningNpcs(state_, touched, fixedFight);
}

bool BattleScreen::active() const {
  return battle_steps::active(state_);
}

bool BattleScreen::reacting() const {
  return battle_steps::reacting(state_);
}

std::optional<game::battle::Outcome> BattleScreen::takeOutcome() {
  return battle_steps::takeOutcome(state_);
}

void BattleScreen::tick(double seconds) {
  battle_steps::tick(state_, seconds);
}

void BattleScreen::showIntro(const EnemyAnchor& anchor) {
  battle_steps::showIntro(state_, anchor);
}

void BattleOrders::command(const ui::UiValue& number) {
  battle_steps::order(*state_, number);
}

void BattleOrders::charge() {
  battle_steps::charge(*state_);
}

void BattleOrders::openBag() {
  if (!battle_steps::heldByIntro(*state_)) {
    battle_steps::openBag(*state_);
  }
}

void BattleOrders::closeBag() {
  battle_steps::closeBag(*state_);
}

void BattleOrders::throwItem(const ui::UiValue& slot) {
  if (const auto* number = std::get_if<double>(&slot);
      number != nullptr && !battle_steps::heldByIntro(*state_)) {
    battle_steps::throwItem(*state_, *number);
  }
}

void BattleOrders::useBag(const ui::UiValue& slot) {
  battle_steps::useBag(*state_, slot);
}

void BattleOrders::close() {
  battle_steps::close(*state_);
}

void BattleOrders::endCount() const {
  battle_steps::endCount(*state_);
}

void BattleOrders::endCounted() const {
  battle_steps::endCounted(*state_);
}

void BattleScreen::pressFinisher() {
  battle_steps::pressFinisher(state_);
}

void BattleOptions::setEnemyHpBars(bool always) {
  battle_steps::setEnemyHpBars(*state_, always);
}

bool BattleDebug::defeatEnemies() {
  return battle_steps::defeatEnemies(*state_);
}

bool BattleDebug::defeatPartner() {
  return battle_steps::defeatPartner(*state_);
}

bool BattleDebug::defeatAlly(game::coop::PlayerId owner) {
  return battle_steps::defeatAlly(*state_, owner);
}

bool BattleDebug::runOutClock(std::string_view side) {
  return battle_steps::runOutClock(*state_, side);
}

void BattleCoopControls::withdrawAlly(game::coop::PlayerId owner) {
  battle_steps::withdrawAlly(*state_, owner);
}

bool BattleCoopControls::commandFromPlayer(game::coop::PlayerId owner,
                                           game::battle::Command command) {
  return battle_steps::commandFromPlayer(*state_, owner, command);
}

bool BattleCoopControls::orderFromPlayer(game::coop::PlayerId owner, std::int32_t order) {
  return battle_steps::orderFromPlayer(*state_, owner, order);
}

bool BattleCoopControls::stanceFromPlayer(game::coop::PlayerId owner, game::battle::Stance stance) {
  return battle_steps::stanceFromPlayer(*state_, owner, stance);
}

void BattleCoopControls::cheer(game::coop::PlayerId from) {
  battle_steps::cheer(*state_, from);
}

bool BattleCoopControls::throwLentItem(game::coop::PlayerId from, std::string_view itemId,
                                       std::optional<game::battle::FighterId> target) {
  return battle_steps::throwLentItem(*state_, from, itemId, target);
}

void BattleCoopControls::closeEnd() {
  battle_steps::close(*state_);
}

bool BattleCoopControls::concedeDuel(game::coop::PlayerId owner) {
  return battle_steps::concedeDuel(*state_, owner);
}

std::optional<game::battle::FighterId> BattleCoopView::fighterOf(game::coop::PlayerId owner) const {
  return battle_steps::fighterOf(*state_, owner);
}

std::vector<game::coop::BattleThrow> BattleCoopView::coopThrows() const {
  return battle_steps::coopThrows(*state_);
}

game::coop::BattlePhase BattleCoopView::coopPhase() const {
  return battle_steps::coopPhase(*state_);
}

} // namespace dwe::app
