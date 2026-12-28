#include <BattleAdapter.hpp>
#include <CollectionRecord.hpp>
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
#include <ranges>
#include <string_view>
#include <utility>

namespace dwe::session {
namespace {

using game::collections::CupDefinition;
using game::tournament::CupProgress;

constexpr std::string_view ClassGrades = "DCBAS";

bool isClass(const CupDefinition& cup) {
  return !cup.added && cup.grade.size() == 1 && ClassGrades.contains(cup.grade);
}

CupState stateOf(const CupDefinition& cup, const std::optional<CupProgress>& progress, bool won,
                 bool entered) {
  if (won) {
    return CupState::Won;
  }
  if (!cup.added && !isClass(cup) && !entered && !(progress && progress->rivals > 0)) {
    return CupState::Unknown;
  }
  return progress && progress->open() ? CupState::Open : CupState::Closed;
}

} // namespace

void TournamentOutlook::readCounter(const game::tournament::ScheduleRules& schedule) {
  if (std::exchange(read_, true) || !schedule.away.counterScript || desc_.files == nullptr) {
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
  read(*schedule.away.counterScript, [](std::int32_t) { return true; });
  for (const auto& [own, script] : schedule.away.ownCounterScripts) {
    read(script, [own](std::int32_t cup) { return cup == own; });
  }
}

bool TournamentOutlook::ready() {
  const auto* schedule = tables_->scheduleRules();
  if (schedule == nullptr || tables_->table() == nullptr || tables_->rules() == nullptr ||
      desc_.story == nullptr || !tournamentSpeciesReady(desc_.battle)) {
    return false;
  }
  readCounter(*schedule);
  return true;
}

bool TournamentOutlook::admits(const CupDefinition& cup, GameSession& session) {
  const assets::DigimonRow* partner = tournamentPartnerRow(*desc_.battle, session);
  if (partner == nullptr) {
    return false;
  }
  if (cup.added) {
    return !cup.entry ||
           game::collections::admits(*cup.entry, {.species = partner->id,
                                                  .stage = partner->level,
                                                  .attribute = partner->type,
                                                  .specialty = partner->special.front()});
  }
  const auto known = cups_.find(cup.index);
  return known != cups_.end() &&
         (std::ranges::contains(known->second.data->eligible, partner->index) ||
          std::ranges::contains(known->second.data->overlevel, partner->index));
}

std::optional<CupProgress> TournamentOutlook::progressOf(const CupDefinition& cup) const {
  if (cup.added) {
    return CupProgress{};
  }
  const auto known = cups_.find(cup.index);
  if (known == cups_.end()) {
    return std::nullopt;
  }
  const auto trigger = [&story = desc_.story->state()](std::int32_t number) {
    return story.trigger(number).value_or(false);
  };
  return game::tournament::cupProgress(*tables_->rules(), *tables_->scheduleRules(),
                                       *known->second.data,
                                       {.trigger = trigger, .localList = known->second.localList});
}

std::vector<std::int32_t> TournamentOutlook::daysHeld(const CupDefinition& cup) const {
  const auto& schedule = *tables_->scheduleRules();
  return std::views::iota(0, schedule.cycleDays) | std::views::filter([&](std::int32_t day) {
           return game::collections::heldOn(cup, tables_->table()->days, day) ||
                  (!cup.added &&
                   std::ranges::contains(schedule.away.ownCounterDays, std::pair{cup.index, day}));
         }) |
         std::ranges::to<std::vector>();
}

bool TournamentOutlook::won(const CupDefinition& cup) const {
  if (const auto trigger = tables_->wonTrigger(cup)) {
    return desc_.story != nullptr && desc_.story->state().trigger(*trigger).value_or(false);
  }
  return desc_.record != nullptr && desc_.record->cupWon(cup.id);
}

bool TournamentOutlook::entered(const CupDefinition& cup) const {
  const auto& story = desc_.story->state();
  return !cup.added && story.trigger(tables_->rules()->registeredTrigger).value_or(false) &&
         story.variable(tables_->rules()->cupVariable).value_or(-1) == cup.index;
}

bool TournamentOutlook::arenaOpen() const {
  const auto* schedule = tables_->scheduleRules();
  return schedule != nullptr && desc_.story != nullptr &&
         (!schedule->away.arenaTrigger ||
          desc_.story->state().trigger(*schedule->away.arenaTrigger).value_or(false));
}

std::vector<OutlookCup> TournamentOutlook::cups(GameSession& session) {
  if (!ready()) {
    return {};
  }
  const bool arena = arenaOpen();
  const auto counters = std::views::keys(tables_->scheduleRules()->away.ownCounterScripts);
  std::vector<OutlookCup> cups;
  for (const CupDefinition& cup : tables_->cups()) {
    std::vector<std::int32_t> days = daysHeld(cup);
    if (days.empty()) {
      continue;
    }
    const auto progress = progressOf(cup);
    const CupState state = stateOf(cup, progress, won(cup), entered(cup));
    if (!arena && (state == CupState::Unknown || !std::ranges::contains(counters, cup.index))) {
      continue;
    }
    if (state == CupState::Unknown) {
      cups.emplace_back().days = std::move(days);
      continue;
    }
    cups.push_back({.name = cup.name,
                    .index = cup.index,
                    .grade = cup.grade,
                    .added = cup.added,
                    .banner = cup.banner,
                    .days = std::move(days),
                    .state = state,
                    .admitsPartner = admits(cup, session),
                    .progress = progress.value_or(CupProgress{})});
  }
  return cups;
}

std::vector<OutlookDay> TournamentOutlook::days(GameSession& session) {
  if (!ready()) {
    return {};
  }
  const auto* schedule = tables_->scheduleRules();
  std::vector<OutlookDay> days(static_cast<std::size_t>(schedule->cycleDays));
  std::vector<std::int32_t> rarity(days.size(), schedule->cycleDays + 1);
  for (const CupDefinition& cup : tables_->cups()) {
    const auto cupDays = daysHeld(cup);
    const auto held = static_cast<std::int32_t>(cupDays.size());
    const auto progress = progressOf(cup);
    const bool open = held > 0 && progress && progress->open() && admits(cup, session);
    for (const std::int32_t at : cupDays) {
      const auto day = static_cast<std::size_t>(at);
      OutlookDay& shown = days[day];
      if (std::pair{!open, held} >= std::pair{!shown.enterable, rarity[day]}) {
        continue;
      }
      shown = {.name = cup.name, .index = cup.index, .added = cup.added, .enterable = open};
      rarity[day] = held;
    }
  }
  return days;
}

} // namespace dwe::session
