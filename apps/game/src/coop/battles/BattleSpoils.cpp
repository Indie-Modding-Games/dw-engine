// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/BattleSpoils.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace dwe::app {

namespace coop = game::coop;

game::story::BattleOutcome storyOutcomeOf(coop::BattleOutcome outcome) {
  switch (outcome) {
  case coop::BattleOutcome::Victory:
    return game::story::BattleOutcome::Victory;
  case coop::BattleOutcome::Fled:
    return game::story::BattleOutcome::Fled;
  case coop::BattleOutcome::Defeat:
    return game::story::BattleOutcome::Defeat;
  }
  return game::story::BattleOutcome::Victory;
}

coop::BattleFighterProfile profileOf(const session::VisitingPartner& partner) {
  coop::BattleFighterProfile profile{
      .species = partner.species,
      .stats = {},
      .hp = partner.hp,
      .mp = partner.mp,
      .chargeMode = static_cast<std::uint8_t>(std::clamp(partner.chargeMode, 0, 255)),
      .equipped = {-1, -1, -1, -1},
      .discipline = partner.condition.discipline,
      .tiredness = partner.condition.tiredness,
      .sick = partner.condition.sick,
      .injured = partner.condition.injured,
      .knownMoves = partner.condition.knownMoves,
      .startStance = static_cast<std::uint8_t>(partner.startStance)};
  std::ranges::copy(partner.stats.values, profile.stats.begin());
  for (std::size_t place = 0; place < profile.equipped.size() && place < partner.equipped.size();
       ++place) {
    if (partner.equipped[place]) {
      profile.equipped[place] =
          static_cast<std::int8_t>(std::clamp(*partner.equipped[place], 0, 127));
    }
  }
  return profile;
}

session::VisitingPartner visitorOf(const coop::BattleFighterProfile& profile) {
  session::VisitingPartner partner{.species = profile.species,
                                   .stats = {},
                                   .hp = profile.hp,
                                   .mp = profile.mp,
                                   .chargeMode = profile.chargeMode,
                                   .equipped = {},
                                   .condition = {.discipline = profile.discipline,
                                                 .tiredness = profile.tiredness,
                                                 .sick = profile.sick,
                                                 .injured = profile.injured,
                                                 .knownMoves = profile.knownMoves},
                                   .startStance =
                                       static_cast<game::battle::Stance>(profile.startStance)};
  std::ranges::copy(profile.stats, partner.stats.values.begin());
  for (std::size_t place = 0; place < profile.equipped.size() && place < partner.equipped.size();
       ++place) {
    if (profile.equipped[place] >= 0) {
      partner.equipped[place] = profile.equipped[place];
    }
  }
  return partner;
}

coop::BattleOutcome coopOutcomeOf(game::battle::Outcome outcome) {
  switch (outcome) {
  case game::battle::Outcome::Victory:
    return coop::BattleOutcome::Victory;
  case game::battle::Outcome::Fled:
    return coop::BattleOutcome::Fled;
  case game::battle::Outcome::Defeat:
    return coop::BattleOutcome::Defeat;
  }
  return coop::BattleOutcome::Victory;
}

coop::BattleSpoils spoilsOf(const game::battle::BattleResult& result) {
  coop::BattleSpoils spoils{.hp = result.partnerHp,
                            .mp = result.partnerMp,
                            .statGains = {},
                            .learnedMoves = result.learnedMoves,
                            .injured = result.injured,
                            .care = {result.care.happiness, result.care.discipline,
                                     result.care.tiredness, result.care.battles},
                            .food = result.foodChange,
                            .livesLost = result.livesLost,
                            .elapsedMinutes = result.elapsedMinutes,
                            .hourCrossed = result.hourCrossed,
                            .lifetimeHoursLost = result.lifetimeHoursLost,
                            .departure = static_cast<std::uint8_t>(result.departure),
                            .commandsLearned = {},
                            .mpDiscountLearned = result.mpDiscountLearned,
                            .counters = {result.counters.attacks, result.counters.bigHits,
                                         result.counters.blocks, result.counters.statusesTaken},
                            .anyoneHit = result.counters.anyoneHit,
                            .partnerHit = result.counters.partnerHit,
                            .frames = result.frames};
  std::ranges::copy(result.statGains, spoils.statGains.begin());
  for (const game::battle::MenuEntry entry : result.commandsLearned) {
    spoils.commandsLearned.push_back(static_cast<std::uint8_t>(entry));
  }
  return spoils;
}

game::battle::BattleResult resultOf(const coop::BattleSpoils& spoils, coop::BattleOutcome outcome,
                                    std::string partnerSpecies) {
  game::battle::BattleResult result;
  switch (outcome) {
  case coop::BattleOutcome::Victory:
    result.outcome = game::battle::Outcome::Victory;
    break;
  case coop::BattleOutcome::Fled:
    result.outcome = game::battle::Outcome::Fled;
    break;
  case coop::BattleOutcome::Defeat:
    result.outcome = game::battle::Outcome::Defeat;
    break;
  }
  result.frames = spoils.frames;
  result.partnerHp = spoils.hp;
  result.partnerMp = spoils.mp;
  std::ranges::copy(spoils.statGains, result.statGains.begin());
  result.learnedMoves = spoils.learnedMoves;
  result.injured = spoils.injured;
  for (const std::uint8_t entry : spoils.commandsLearned) {
    if (entry <= static_cast<std::uint8_t>(game::battle::MenuEntry::Techniques)) {
      result.commandsLearned.push_back(static_cast<game::battle::MenuEntry>(entry));
    }
  }
  result.mpDiscountLearned = spoils.mpDiscountLearned;
  result.partnerSpecies = std::move(partnerSpecies);
  result.care = {.happiness = spoils.care[0],
                 .discipline = spoils.care[1],
                 .tiredness = spoils.care[2],
                 .battles = spoils.care[3]};
  result.foodChange = spoils.food;
  result.livesLost = spoils.livesLost;
  result.elapsedMinutes = spoils.elapsedMinutes;
  result.hourCrossed = spoils.hourCrossed;
  result.lifetimeHoursLost = spoils.lifetimeHoursLost;
  if (spoils.departure <= static_cast<std::uint8_t>(game::battle::Departure::KnockedOut)) {
    result.departure = static_cast<game::battle::Departure>(spoils.departure);
  }
  result.counters.attacks = spoils.counters[0];
  result.counters.bigHits = spoils.counters[1];
  result.counters.blocks = spoils.counters[2];
  result.counters.statusesTaken = spoils.counters[3];
  result.counters.anyoneHit = spoils.anyoneHit;
  result.counters.partnerHit = spoils.partnerHit;
  return result;
}

} // namespace dwe::app
