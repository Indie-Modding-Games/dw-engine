// The battle screen's part in a co-op battle (apps/docs/architecture/multiplayer.md, §6 decision
// 3): an engine addition, the original has no online play. The battle runs here, on the host; the
// other player's commands, cheers and items arrive from its own game.
#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/player_retreat.hpp>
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

#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "battle/BattlePoint.hpp"
#include "battle/screen/BattleScreenSteps.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace battle_steps {
namespace {

using game::battle::BattleKind;

// The fighter a player's command moves: none before the fight or during its intro, nor this
// game's own partner unless the player is its visitor.
std::optional<game::battle::FighterId> commandedFighter(const BattleScreenState& s,
                                                        game::coop::PlayerId owner) {
  const std::optional<game::battle::FighterId> fighter = fighterOf(s, owner);
  if (!s.fight.battle || s.opening.intro || !fighter ||
      (*fighter == game::battle::PartnerId && !s.coop.visiting)) {
    return std::nullopt;
  }
  return fighter;
}

} // namespace

game::coop::BattlePhase coopPhase(const BattleScreenState& s) {
  if (s.opening.intro) {
    return game::coop::BattlePhase::Intro;
  }
  if (s.fight.battle) {
    return game::coop::BattlePhase::Fight;
  }
  if (s.victory.victoryPoseSeconds || s.victory.matchEndSeconds) {
    return game::coop::BattlePhase::Victory;
  }
  if (s.fight.ending) {
    return game::coop::BattlePhase::End;
  }
  return game::coop::BattlePhase::Closing;
}

void addCoopAllies(const BattleScreenState& s, session::BattleRequest& request) {
  if (s.desc.scene == nullptr || request.kind != BattleKind::Normal || request.timeLimit ||
      request.tamerless) {
    return;
  }
  // The enemies scale by the partners that fight and the players who help (an engine addition,
  // apps/docs/architecture/coop-difficulty.md); one partner without helpers keeps the original's.
  request.coopScaling = s.coop.scaling;
  for (const BattleCoopAlly& ally : s.coop.allies) {
    const auto standing = s.desc.scene->parts().coop.coopViews.coopStandingOf(ally.owner);
    if (!standing) {
      continue;
    }
    request.allies.push_back({.visitor = ally.visitor,
                              .partner = battlePointOf(standing->partner),
                              .tamer = battlePointOf(standing->player),
                              .owner = ally.owner});
    core::logInfo("coop: player {}'s partner joins the battle", ally.owner);
  }
}

std::optional<game::battle::FighterId> fighterOf(const BattleScreenState& s,
                                                 game::coop::PlayerId owner) {
  if (!s.fight.battle) {
    return std::nullopt;
  }
  if (s.coop.duelRival && owner == *s.coop.duelRival) {
    return game::battle::RivalId;
  }
  for (const game::battle::AllyState& ally : s.fight.battle->state().allies) {
    if (ally.owner == owner) {
      return ally.id;
    }
  }
  // The fighting partner is the visitor's in a visitor's battle, this game's own otherwise.
  if (owner == (s.coop.visiting ? s.coop.visitorOwner : game::coop::HostPlayerId)) {
    return game::battle::PartnerId;
  }
  return std::nullopt;
}

void withdrawAlly(BattleScreenState& s, game::coop::PlayerId owner) {
  if (!s.fight.battle) {
    return;
  }
  for (const game::battle::AllyState& ally : s.fight.battle->state().allies) {
    if (ally.owner == owner && !ally.released) {
      withdrawCoopAlly(*s.fight.battle, ally.id);
      core::logInfo("coop: player {} left the battle, its partner runs off", owner);
    }
  }
}

std::optional<std::int32_t> npcOfFighter(const BattleScreenState& s, game::battle::FighterId id) {
  if (id == game::battle::PartnerId || id > s.fight.fighterNpcs.size()) {
    return std::nullopt;
  }
  return s.fight.fighterNpcs[id - 1];
}

game::battle::FighterId throwTargetOf(const BattleScreenState& s, game::battle::FighterId thrower) {
  if (s.fight.battle && !s.fight.battle->state().fighters.at(thrower).gone()) {
    return thrower;
  }
  return game::battle::PartnerId;
}

std::optional<game::battle::FighterId> coopTargetOf(const BattleScreenState& s,
                                                    std::optional<game::battle::FighterId> target) {
  if (!s.fight.battle || !target) {
    return std::nullopt;
  }
  const game::battle::BattleState& state = s.fight.battle->state();
  if (*target >= state.fighters.size() || !state.isPlayerSide(*target) ||
      state.fighters.at(*target).gone()) {
    return std::nullopt;
  }
  return target;
}

bool commandFromPlayer(BattleScreenState& s, game::coop::PlayerId owner,
                       game::battle::Command command) {
  const std::optional<game::battle::FighterId> fighter = commandedFighter(s, owner);
  if (!fighter) {
    return false;
  }
  if (auto taken = s.fight.battle->command(command, *fighter); !taken) {
    core::logInfo("coop: player {}'s command {} was refused: {}", owner, static_cast<int>(command),
                  taken.error().message);
    return false;
  }
  if (*fighter == game::battle::PartnerId) {
    shout(s, command);
  }
  publish(s);
  return true;
}

bool orderFromPlayer(BattleScreenState& s, game::coop::PlayerId owner, std::int32_t order) {
  const std::optional<game::battle::FighterId> fighter = commandedFighter(s, owner);
  if (!fighter) {
    return false;
  }
  const auto slot = static_cast<std::size_t>(order % game::coop::OrderSlots);
  const std::int32_t target = (order / game::coop::OrderSlots) - 1;
  if (auto taken = s.fight.battle->order(
          slot,
          target < 0 ? std::nullopt
                     : std::optional<game::battle::FighterId>{static_cast<game::battle::FighterId>(
                           target)},
          *fighter);
      !taken) {
    core::logInfo("coop: player {}'s order {} was refused: {}", owner, order,
                  taken.error().message);
    return false;
  }
  publish(s);
  return true;
}

bool stanceFromPlayer(BattleScreenState& s, game::coop::PlayerId owner,
                      game::battle::Stance stance) {
  const std::optional<game::battle::FighterId> fighter = commandedFighter(s, owner);
  if (!fighter) {
    return false;
  }
  if (auto taken = s.fight.battle->setStance(stance, *fighter); !taken) {
    return false;
  }
  publish(s);
  return true;
}

void cheer(BattleScreenState& s, game::coop::PlayerId from) {
  if (!s.fight.battle || s.opening.intro) {
    return;
  }
  const game::battle::FinisherState& finisher = s.fight.battle->state().finisher;
  if (finisher.charging && fighterOf(s, from) == finisher.fighter) {
    s.fight.battle->pressFinisherCharge();
  } else {
    s.fight.battle->cheerFinisher();
  }
}

bool throwLentItem(BattleScreenState& s, game::coop::PlayerId from, std::string_view itemId,
                   std::optional<game::battle::FighterId> target) {
  if (!s.fight.battle || s.opening.intro || s.desc.inventory == nullptr) {
    return false;
  }
  const std::optional<assets::ItemHandle> item = s.desc.inventory->items().handleOf(itemId);
  if (!item) {
    core::logInfo("coop: the other player's item {} is not in this game's items", itemId);
    return false;
  }
  game::inventory::Inventory& bag = s.desc.inventory->inventory();
  if (!bag.add(*item, 1).taken()) {
    core::logInfo("coop: no room to lend the other player's item {}", itemId);
    return false;
  }
  // A player with a partner of its own in the battle throws from where it stands, at it or at the
  // partner it picked; a helper throws as this game's player does (#363), at the one it picked.
  const std::optional<game::battle::FighterId> own = fighterOf(s, from);
  const game::battle::FighterId thrower = own.value_or(game::battle::PartnerId);
  const std::optional<game::battle::FighterId> picked = coopTargetOf(s, target);
  auto thrown = own || picked ? s.desc.battle->throwItem(*s.fight.battle, *item, thrower,
                                                         picked.value_or(throwTargetOf(s, thrower)))
                              : s.desc.battle->throwItem(*s.fight.battle, *item);
  if (!thrown || thrown->outcome != game::inventory::UseOutcome::Used) {
    bag.remove(*item, 1);
    core::logInfo("coop: the other player's item {} was not thrown{}", itemId,
                  thrown ? std::string{} : ": " + thrown.error().message);
    return false;
  }
  core::logInfo("coop: player {} threw {}", from, itemId);
  // Its body throws it where this game draws one; the fighting partner's thrower is this game's
  // own player in a helper's throw (#363).
  startThrow(s, *item, thrower, own ? std::optional<game::coop::PlayerId>{from} : std::nullopt);
  publish(s);
  return true;
}

} // namespace battle_steps
} // namespace dwe::app
