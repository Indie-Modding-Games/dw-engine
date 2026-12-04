// A friendly duel between two players' partners on the host's game (#458;
// apps/docs/architecture/coop-combat.md, "Friendly duels"): an engine addition, the original has no
// online play. The battle is a versus match whose rival is the other player's partner; it ends
// with no end box and nothing of it reaches the session.
#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <BattleEffects.hpp>
#include <BattleIntro.hpp>
#include <BattleTextKeys.hpp>
#include <BattleView.hpp>
#include <CommandShout.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <DamageNumbers.hpp>
#include <DigimonTable.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PlayerRetreat.hpp>
#include <ScreensCommandMenu.hpp>
#include <ScreensDeathCountdown.hpp>
#include <ScreensEnemyHpBars.hpp>
#include <ScreensFinisherGauge.hpp>
#include <ScreensPartnerBars.hpp>
#include <ScreensStunSigns.hpp>
#include <SessionMusic.hpp>
#include <Ui.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "battle/screen/BattleScreenSteps.hpp"

namespace dwe::app {

namespace battle_steps {

void finishDuel(BattleScreenState& s, const game::battle::BattleResult& result) {
  s.coop.outcome = result.outcome;
  s.coop.duelResult = result;
  s.fight.won = false;
  s.hud.numbers.clear();
  publishNumbers(s);
  core::logInfo("coop: the friendly duel ended: {}{}", game::battle::outcomeTextKey(result.outcome),
                result.draw ? " (a draw)" : "");
  s.fight.ending = true;
  close(s);
}

bool concedeDuel(BattleScreenState& s, game::coop::PlayerId owner) {
  if (!s.fight.battle || !s.coop.duelRival) {
    return false;
  }
  const std::optional<game::battle::FighterId> side = fighterOf(s, owner);
  if (!side) {
    return false;
  }
  s.fight.battle->concede(*side);
  core::logInfo("coop: player {} gave the duel up", owner);
  return true;
}

} // namespace battle_steps
} // namespace dwe::app
