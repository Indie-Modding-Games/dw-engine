#include <BattleAdapter.hpp>
#include <CollectionsCupList.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <PackYaml.hpp>
#include <StoryAdapter.hpp>
#include <TournamentLookups.hpp>
#include <TournamentOutlook.hpp>
#include <TournamentTables.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <utility>

namespace dwe::session {
namespace {

using game::collections::CupDefinition;

std::int32_t daysHeld(const CupDefinition& cup, std::span<const std::vector<std::int32_t>> schedule,
                      std::int32_t cycle) {
  std::int32_t held = 0;
  for (std::int32_t day = 0; day < cycle; ++day) {
    held += game::collections::heldOn(cup, schedule, day) ? 1 : 0;
  }
  return held;
}

} // namespace

void TournamentOutlook::readCounter(const game::tournament::ScheduleRules& schedule) {
  if (std::exchange(read_, true) || !schedule.counterScript || desc_.files == nullptr) {
    return;
  }
  const auto read = [&](std::int32_t script, auto wanted) {
    const auto listing = readPackYaml(*desc_.files, std::format("script/dg/{:03}", script));
    if (!listing) {
      core::logDebug("tournament: the outlook has no script {}: {}", script,
                     listing.error().message);
      return;
    }
    const auto local = game::tournament::sectionList(*listing, schedule.localListSection);
    for (const CupDefinition& cup : tables_->cups()) {
      if (auto data = game::tournament::cupDataOf(*listing, cup.index); data && wanted(cup.index)) {
        cups_[cup.index] = {.data = std::move(*data), .localList = local};
      }
    }
  };
  read(*schedule.counterScript, [](std::int32_t) { return true; });
  for (const auto& [own, script] : schedule.ownCounterScripts) {
    read(script, [own](std::int32_t cup) { return cup == own; });
  }
}

bool TournamentOutlook::enterable(const CupDefinition& cup, GameSession& session) {
  const assets::DigimonRow* partner = tournamentPartnerRow(*desc_.battle, session);
  const auto known = cups_.find(cup.index);
  if (partner == nullptr) {
    return false;
  }
  if (cup.added || known == cups_.end()) {
    return cup.added && (!cup.entry || game::collections::admits(
                                           *cup.entry, {.species = partner->id,
                                                        .stage = partner->level,
                                                        .attribute = partner->type,
                                                        .specialty = partner->special.front()}));
  }
  const auto trigger = [&story = desc_.story->state()](std::int32_t number) {
    const auto set = story.trigger(number);
    return set && *set;
  };
  const CounterCup& counter = known->second;
  return (std::ranges::contains(counter.data->eligible, partner->index) ||
          std::ranges::contains(counter.data->overlevel, partner->index)) &&
         game::tournament::cupOpen(*tables_->rules(), *tables_->scheduleRules(), *counter.data,
                                   {.trigger = trigger, .localList = counter.localList});
}

std::vector<OutlookDay> TournamentOutlook::days(GameSession& session) {
  const auto* schedule = tables_->scheduleRules();
  const auto* table = tables_->table();
  if (schedule == nullptr || table == nullptr || tables_->rules() == nullptr ||
      desc_.story == nullptr || !tournamentSpeciesReady(desc_.battle)) {
    return {};
  }
  readCounter(*schedule);
  std::vector<OutlookDay> days(static_cast<std::size_t>(schedule->cycleDays));
  std::vector<std::int32_t> rarity(days.size(), schedule->cycleDays + 1);
  for (const CupDefinition& cup : tables_->cups()) {
    const std::int32_t held = daysHeld(cup, table->days, schedule->cycleDays);
    const bool open = held > 0 && enterable(cup, session);
    for (std::size_t day = 0; day < days.size() && held > 0; ++day) {
      OutlookDay& shown = days[day];
      if (!game::collections::heldOn(cup, table->days, static_cast<std::int32_t>(day)) ||
          std::pair{!open, held} >= std::pair{!shown.enterable, rarity[day]}) {
        continue;
      }
      shown = {.name = cup.name, .index = cup.index, .added = cup.added, .enterable = open};
      rarity[day] = held;
    }
  }
  return days;
}

} // namespace dwe::session
