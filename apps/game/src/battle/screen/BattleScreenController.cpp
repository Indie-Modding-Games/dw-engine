#include "battle/screen/BattleScreenController.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/text_keys.hpp>

#include <cstdint>

#include "battle/screen/BattleScreenSteps.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {

namespace {

// battle_ui.c: tickBitBox and renderPostBattleStatsBox: the end box's count, a sound for each point
// and bit, and another once the bits are all in; both in slot 0.
constexpr std::int64_t EndCountSound = 0x16;
constexpr std::int64_t EndCountedSound = 0x17;

} // namespace

bool BattleScreenController::opening() const {
  return s_->opening.intro.has_value();
}

bool BattleScreenController::fightRuns() const {
  return s_->fight.battle.has_value();
}

void BattleScreenController::command(double number) {
  BattleScreenState& s = *s_;
  if (s.opening.intro && !battle_steps::openingStance(s, number)) {
    return;
  }
  // Each player commands their own partner: a visitor's takes its player's commands
  // (commandFromPlayer); in its battle this player commands its own ally, if it fights.
  if (!s.fight.battle || !s.coop.localFighter) {
    return;
  }
  const auto chosen = static_cast<game::battle::Command>(static_cast<int>(number));
  if (auto taken = s.fight.battle->command(chosen, *s.coop.localFighter); !taken) {
    core::logInfo("{}",
                  core::formatMessage(messages::BattleCommandRefused,
                                      game::battle::commandTextKey(chosen), taken.error().message));
  } else if (*s.coop.localFighter == game::battle::PartnerId) {
    battle_steps::shout(s, chosen);
  }
}

void BattleScreenController::charge() {
  BattleScreenState& s = *s_;
  if (!s.fight.battle) {
    return;
  }
  // Another player's finisher takes this player's press as a cheer (co-op).
  const game::battle::FinisherState& finisher = s.fight.battle->state().finisher;
  // A duelist charges only its own finisher; a duel's spectator does nothing.
  if (s.coop.duelRival &&
      (!s.coop.localFighter || (finisher.fighter && finisher.fighter != s.coop.localFighter))) {
    return;
  }
  if (!finisher.fighter || finisher.fighter == s.coop.localFighter) {
    s.fight.battle->pressFinisherCharge();
  } else {
    s.fight.battle->cheerFinisher();
  }
}

void BattleScreenController::openBag() {
  battle_steps::openBag(*s_);
}

void BattleScreenController::closeBag() {
  BattleScreenState& s = *s_;
  if (s.fight.battle) {
    s.fight.battle->closeBag(s.coop.localFighter.value_or(game::battle::PartnerId));
    battle_steps::publish(s);
  }
}

void BattleScreenController::throwItem(double slot) {
  battle_steps::throwItem(*s_, slot);
}

void BattleScreenController::close() {
  battle_steps::close(*s_);
}

void BattleScreenController::endCount() {
  // A point or a bit counted, one a frame, so not logged.
  battle_steps::playSound(*s_, EndCountSound);
}

void BattleScreenController::endCounted() {
  core::logDebug("[port:audio] tickBitBox (battle_ui.c:448): the bits are in; "
                 "playSound(0, 0x17)");
  battle_steps::playSound(*s_, EndCountedSound);
}

} // namespace dwe::app
