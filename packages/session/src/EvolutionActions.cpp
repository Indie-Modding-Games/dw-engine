#include <CoreLog.hpp>
#include <EvolutionActions.hpp>
#include <EvolutionCatalog.hpp>
#include <EvolutionHold.hpp>
#include <EvolutionRecord.hpp>
#include <EvolutionSources.hpp>
#include <GameClock.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>
#include <SessionMessages.hpp>

#include <algorithm>
#include <string>

namespace dwe::session {

namespace {

using game::evolution::BaseStats;
using game::evolution::EvolutionResult;
using game::evolution::EvolutionTables;
using game::partner::Stat;
using game::partner::StatBlock;
using messages::formatMessage;

StatBlock statBlockOf(const BaseStats& stats) {
  StatBlock block;
  block[Stat::Hp] = stats.hp;
  block[Stat::Mp] = stats.mp;
  block[Stat::Offense] = stats.offense;
  block[Stat::Defense] = stats.defense;
  block[Stat::Speed] = stats.speed;
  block[Stat::Brain] = stats.brains;
  return block;
}

// Each stat at most its limit (evl.c: EVL_clampBaseStats: 9999 HP and MP, 999 the rest, from
// care.limits).
StatBlock clampedToLimits(StatBlock stats, const game::partner::CareLimits& limits) {
  for (const Stat stat : game::partner::AllStats) {
    const bool hpOrMp = stat == Stat::Hp || stat == Stat::Mp;
    stats[stat] = std::min(stats[stat], hpOrMp ? limits.hpMpMax : limits.statMax);
  }
  return stats;
}

// The evolution's stats: the virus form's rebuilt ones or the gains, with HP and MP within the new
// maximums.
void applyStats(GameSession& session, const EvolutionResult& result) {
  game::partner::Partner& partner = session.partner();
  if (result.restoredStats) {
    // Back from the virus form: set, then each stat at its limit, with no cap per gain (decision of
    // 2026-10-20).
    game::partner::PartnerStats stats = partner.state().stats;
    stats.base = clampedToLimits(statBlockOf(*result.restoredStats),
                                 session.rules().partnerRules().care.limits);
    partner.growth().setStats(stats);
  } else {
    partner.growth().addStatGains(statBlockOf(result.statChange));
  }
  // evl.c: EVL_applyEvolution keeps the current HP and MP within the new maximums.
  game::partner::PartnerStats stats = partner.state().stats;
  stats.currentHp = std::min(stats.currentHp, stats.base[Stat::Hp]);
  stats.currentMp = std::min(stats.currentMp, stats.base[Stat::Mp]);
  partner.growth().setStats(stats);
}

// The rest of the evolution's effects on the partner and the tamer, after its moves.
void applyCounters(GameSession& session, const EvolutionResult& result,
                   const EvolutionTables& tables) {
  game::partner::Partner& partner = session.partner();
  partner.growth().setWeight(result.weight);
  game::partner::EvolutionCounters counters = partner.state().evolution;
  counters.careMistakes = result.careMistakes;
  counters.battles = result.battles;
  counters.hours = result.evolutionTimer;
  partner.growth().setEvolutionCounters(counters);
  partner.health().addLifetime(result.lifetimeBonusHours);
  if (result.tamerLevelChance > 0) {
    session.progress().addTamerLevel(result.tamerLevelChance,
                                     session.rules().sessionRules().tamer.evolutionLevelGain);
  }
  if (result.restartsVirusBar) {
    partner.growth().restartVirusBar();
  }
  if (result.virusBackup) {
    partner.growth().setVirusBackup(
        {.species = std::string{tables.idOf(result.virusBackup->species)},
         .stats = statBlockOf(result.virusBackup->stats)});
  }
}

} // namespace

bool EvolutionActions::useItem(GameSession& session, std::string_view item) {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return false;
  }
  const auto inputs = sources_->inputsOf(session, NoScriptRunning);
  if (!inputs) {
    return false;
  }
  auto result = evolution->useItem(*inputs, record_->synced(), item);
  if (!result) {
    return false;
  }
  apply(session, *result);
  return true;
}

bool EvolutionActions::returnFromVirus(GameSession& session) {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return false;
  }
  const auto inputs = sources_->inputsOf(session, ScriptRunning);
  if (!inputs) {
    return false;
  }
  auto result = evolution->returnFromVirus(*inputs, record_->synced());
  if (!result) {
    return false;
  }
  apply(session, *result);
  session.care().afterCommand();
  return true;
}

core::Result<bool> EvolutionActions::evolveByScript(GameSession& session,
                                                    std::string_view species) {
  return evolveInto(session, species, &game::evolution::Evolution::evolveByScript);
}

core::Result<bool> EvolutionActions::evolveByCheat(GameSession& session, std::string_view species) {
  return evolveInto(session, species, &game::evolution::Evolution::evolveByCheat);
}

core::Result<bool> EvolutionActions::evolveInto(GameSession& session, std::string_view species,
                                                IntoForm into) {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return core::fail(std::string{messages::EvolutionNotRead});
  }
  const auto target = evolution->tables().find(species);
  if (!target) {
    return core::fail(formatMessage(messages::UnknownEvolutionForm, species));
  }
  const auto inputs = sources_->inputsOf(session, ScriptRunning);
  if (!inputs) {
    return false;
  }
  auto result = (evolution->*into)(*inputs, record_->synced(), *target);
  if (!result) {
    return false;
  }
  apply(session, *result);
  session.care().afterCommand();
  return true;
}

std::optional<game::evolution::EvolutionOutlook>
EvolutionActions::outlook(const GameSession& session) const {
  const auto inputs = sources_->inputsOf(session, sources_->scriptRunning());
  if (!inputs) {
    return std::nullopt;
  }
  return catalog_->evolution()->outlook(*inputs, record_->syncedCopy());
}

bool EvolutionActions::commitHeld(GameSession& session) {
  auto result = hold_->take();
  if (!result || !apply(session, *result)) {
    return false;
  }
  session.care().afterCommand();
  return true;
}

bool EvolutionActions::apply(GameSession& session, const EvolutionResult& result) {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return false;
  }
  hold_->clear();
  game::partner::Partner& partner = session.partner();
  const EvolutionTables& tables = evolution->tables();
  const std::string target{tables.idOf(result.target)};
  const std::string from = partner.state().species;
  if (auto changed = partner.lineage().changeSpecies(target, session.clock()); !changed) {
    core::logError("{}",
                   formatMessage(messages::EvolutionNotApplied, target, changed.error().message));
    return false;
  }
  applyStats(session, result);
  sources_->evolveMoves(result);
  applyCounters(session, result, tables);
  record_->recordApplied(result);
  session.autosave().requestAutosave(game::save::AutosaveReason::Evolution);
  session.hooks().evolved(from, target);
  record_->queueShown(result);
  return true;
}

} // namespace dwe::session
