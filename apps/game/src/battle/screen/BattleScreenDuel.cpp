// A friendly duel between two players' partners on the host's game (#458;
// apps/docs/architecture/coop-combat.md, "Friendly duels"): an engine addition, the original has no
// online play. The battle is a versus match whose rival is the other player's partner; it ends
// with no end box and nothing of it reaches the session.
#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/player_retreat.hpp>
#include <dwe/game/battle/text_keys.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/screens/battle_intro.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/command_shout.hpp>
#include <dwe/screens/damage_numbers.hpp>
#include <dwe/screens/death_countdown.hpp>
#include <dwe/screens/enemy_hp_bars.hpp>
#include <dwe/screens/finisher_gauge.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/screens/stun_signs.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/battle_effects.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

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
