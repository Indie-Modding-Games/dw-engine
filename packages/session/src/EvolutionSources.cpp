#include <BattleAdapter.hpp>
#include <EvolutionCatalog.hpp>
#include <EvolutionSources.hpp>
#include <GameClock.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>
#include <StoryAdapter.hpp>
#include <TournamentAdapter.hpp>

#include <cstdint>
#include <string>

namespace dwe::session {

namespace {

using game::evolution::BaseStats;
using game::evolution::EvolutionInputs;
using game::evolution::EvolutionTables;
using game::partner::Stat;
using game::partner::StatBlock;

BaseStats baseStatsOf(const StatBlock& stats) {
  return {.hp = stats[Stat::Hp],
          .mp = stats[Stat::Mp],
          .offense = stats[Stat::Offense],
          .defense = stats[Stat::Defense],
          .speed = stats[Stat::Speed],
          .brains = stats[Stat::Brain]};
}

std::string mapIdOf(const GameSession& session) {
  const std::optional<FieldPlace> place = session.field().currentPlace();
  return place ? place->map : std::string{};
}

// Whether a story trigger is set, for the gates of the hidden content; empty without a story.
std::function<bool(std::int32_t)> triggerReader(const StoryAdapter* story) {
  if (story == nullptr) {
    return {};
  }
  return [story](std::int32_t trigger) { return story->state().trigger(trigger).value_or(false); };
}

// Whether a cup was won, from the tournaments; nothing without them.
std::function<bool(std::int32_t)> cupReader(const TournamentAdapter* tournament) {
  if (tournament == nullptr) {
    return {};
  }
  return [tournament](std::int32_t cup) { return tournament->cupWon(cup); };
}

std::int32_t masteredMoves(const BattleAdapter* battle,
                           const game::evolution::Evolution& evolution) {
  if (battle == nullptr) {
    return 0;
  }
  return game::evolution::countMasteredMoves(evolution.rules().requirements,
                                             battle->moveBook().moves().learned,
                                             evolution.tables().moves());
}

std::optional<game::evolution::VirusBackup>
virusBackupOf(const game::partner::PartnerState& partner, const EvolutionTables& tables) {
  const auto kept = tables.find(partner.virusBackup.species);
  if (!kept) {
    return std::nullopt;
  }
  return game::evolution::VirusBackup{.species = *kept,
                                      .stats = baseStatsOf(partner.virusBackup.stats)};
}

} // namespace

bool EvolutionSources::scriptRunning() const {
  return story_ != nullptr && story_->scriptRunning();
}

std::optional<EvolutionInputs> EvolutionSources::inputsOf(const GameSession& session,
                                                          bool scriptRunning) const {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return std::nullopt;
  }
  const game::partner::PartnerState& partner = session.partner().state();
  const EvolutionTables& tables = evolution->tables();
  const auto species = tables.find(partner.species);
  if (!species) {
    return std::nullopt;
  }
  const std::optional<game::evolution::VirusBackup> backup = virusBackupOf(partner, tables);
  return EvolutionInputs{.species = *species,
                         .stats = baseStatsOf(partner.stats.base),
                         .weight = partner.weight,
                         .careMistakes = partner.evolution.careMistakes,
                         .discipline = partner.mood.discipline,
                         .happiness = partner.mood.happiness,
                         .tiredness = partner.mood.tiredness,
                         .battles = partner.evolution.battles,
                         .learnedMoves = masteredMoves(battle_, *evolution),
                         .ageDays = partner.life.age,
                         .evolutionTimer = partner.evolution.hours,
                         .map = catalog_->evolutionMap(mapIdOf(session)),
                         .tamerFree = session.field().careContext().tamerIdle,
                         .scriptPaused = !scriptRunning,
                         .virusForm =
                             tables.find(session.rules().partnerRules().care.toilet.virusForm),
                         .virusBackup = backup,
                         // The hidden content's gates: story triggers, the hour of the day and
                         // the cups won.
                         .trigger = triggerReader(story_),
                         .hourOfDay = session.clock().time().hour,
                         .cupWon = cupReader(tournament_)};
}

void EvolutionSources::teachWithoutTechniques(const GameSession& session) const {
  if (battle_ != nullptr) {
    battle_->moveBook().teachWithoutTechniques(session);
  }
}

void EvolutionSources::evolveMoves(const game::evolution::EvolutionResult& result) const {
  if (battle_ != nullptr) {
    battle_->moveBook().evolveMoves(result.learnedMove, result.equippedMoves);
  }
}

} // namespace dwe::session
