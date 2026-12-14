#include <CollectionsCupList.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::collections {

namespace {

constexpr std::array<std::string_view, CupFilterCount> FilterNames{"all", "today", "not_won",
                                                                   "added", "curling"};

bool passes(const CupListRow& row, CupFilter filter) {
  switch (filter) {
  case CupFilter::All:
    return true;
  case CupFilter::Today:
    return row.today;
  case CupFilter::NotWon:
    return !row.won;
  case CupFilter::Added:
    return row.cup->added;
  case CupFilter::Curling:
    return row.cup->game == CupGame::Curling;
  }
  return true;
}

std::int32_t dayAfter(std::int32_t day, std::int32_t cycleDays) {
  return cycleDays > 0 ? (day + 1) % cycleDays : 0;
}

} // namespace

bool heldOn(const CupDefinition& cup, std::span<const std::vector<std::int32_t>> schedule,
            std::int32_t day) {
  const auto at = static_cast<std::size_t>(std::max(day, 0));
  const bool scheduled = at < schedule.size() && std::ranges::contains(schedule[at], cup.index);
  return scheduled || std::ranges::contains(cup.days, day);
}

std::vector<CupListRow> listCups(std::span<const CupDefinition> cups, const CupListFacts& facts,
                                 CupFilter filter) {
  std::vector<CupListRow> rows;
  const std::int32_t tomorrow = dayAfter(facts.cycleDay, facts.cycleDays);
  for (const CupDefinition& cup : cups) {
    CupListRow row{.cup = &cup,
                   .won = facts.won && facts.won(cup),
                   .today = heldOn(cup, facts.schedule, facts.cycleDay),
                   .tomorrow = heldOn(cup, facts.schedule, tomorrow),
                   .admitsPartner = facts.admits && facts.admits(cup)};
    if (passes(row, filter)) {
      rows.push_back(row);
    }
  }
  return rows;
}

std::string_view filterName(CupFilter filter) {
  return FilterNames.at(static_cast<std::size_t>(filter));
}

CupFilter nextFilter(CupFilter filter) {
  return static_cast<CupFilter>((static_cast<std::size_t>(filter) + 1) % CupFilterCount);
}

} // namespace dwe::game::collections
