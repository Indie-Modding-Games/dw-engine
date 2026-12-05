#include <CoreLog.hpp>
#include <PackYaml.hpp>
#include <SpeciesExtra.hpp>
#include <StoryGameOrders.hpp>
#include <TournamentLookups.hpp>
#include <TournamentTables.hpp>

#include <utility>

namespace dwe::session {

namespace {

using game::tournament::TournamentSectionName;

constexpr std::string_view StadiumData = "data/stadium";
constexpr std::string_view TournamentData = "data/tournaments";

struct Registration {
  game::tournament::ScheduleRules schedule;
  game::tournament::TournamentTable table;
};

// The registration's schedule and data/tournaments; none, with a warning, without the table.
core::Result<std::optional<Registration>> readRegistration(const assets::VirtualFileSystem& files,
                                                           const ruleset::Section& section) {
  auto schedule = game::tournament::parseScheduleRules(section);
  if (!schedule) {
    return std::unexpected{schedule.error()};
  }
  auto tournaments = readPackYaml(files, TournamentData);
  auto table =
      tournaments
          ? game::tournament::parseTournamentTable(*tournaments)
          : core::Result<game::tournament::TournamentTable>{std::unexpected{tournaments.error()}};
  if (!table) {
    core::logWarning("[port:tournament] {} is not read ({}): no registration", TournamentData,
                     table.error().message);
    return std::optional<Registration>{};
  }
  return std::optional<Registration>{
      Registration{.schedule = std::move(*schedule), .table = std::move(*table)}};
}

std::int32_t limitOf(const StoryValueRules& values, ScriptStat stat) {
  return values.statLimits.at(static_cast<std::size_t>(stat));
}

// The record's limits of the story_values section; none without it.
core::Result<std::optional<TournamentRecordLimits>> readLimits(const ruleset::Ruleset& rules) {
  const ruleset::Section* values = rules.section(StoryValuesSection);
  if (values == nullptr) {
    return std::optional<TournamentRecordLimits>{};
  }
  auto limits = readStoryValueRules(*values);
  if (!limits) {
    return std::unexpected{limits.error()};
  }
  return std::optional<TournamentRecordLimits>{
      TournamentRecordLimits{.won = limitOf(*limits, ScriptStat::TournamentsWon),
                             .wins = limitOf(*limits, ScriptStat::TournamentWins),
                             .lost = limitOf(*limits, ScriptStat::TournamentsLost)}};
}

} // namespace

core::Result<void> TournamentTables::read(const ruleset::Ruleset& rules) {
  rules_.reset();
  arenas_.clearBoard();
  extraPrizes_.clear();
  medalRules_.reset();
  const ruleset::Section* section = rules.section(TournamentSectionName);
  if (section == nullptr || files_ == nullptr) {
    return {};
  }
  auto stadium = readPackYaml(*files_, StadiumData);
  if (!stadium) {
    core::logWarning("[port:tournament] {} is not read ({}): no tournaments", StadiumData,
                     stadium.error().message);
    return {};
  }
  if (auto cups = readCups(rules, *section, *stadium); !cups) {
    return cups;
  }
  schedule_.reset();
  table_.reset();
  auto registration = readRegistration(*files_, *section);
  if (!registration) {
    return std::unexpected{registration.error()};
  }
  if (*registration) {
    schedule_ = std::move((*registration)->schedule);
    table_ = std::move((*registration)->table);
  }
  auto limits = readLimits(rules);
  if (!limits) {
    return std::unexpected{limits.error()};
  }
  if (*limits) {
    limits_ = **limits;
  }
  return {};
}

core::Result<void> TournamentTables::readCups(const ruleset::Ruleset& rules,
                                              const ruleset::Section& section,
                                              const core::YamlNode& stadium) {
  auto read = game::tournament::parseTournamentRules(section, stadium);
  if (!read) {
    return std::unexpected{read.error()};
  }
  rules_ = std::move(*read);
  if (auto arenas = arenas_.readArenas(section); !arenas) {
    return arenas;
  }
  auto bracketRules = game::tournament::parseBracketRules(section);
  if (!bracketRules) {
    return std::unexpected{bracketRules.error()};
  }
  auto prizes = game::tournament::parseExtraPrizes(section);
  if (!prizes) {
    return std::unexpected{prizes.error()};
  }
  extraPrizes_ = std::move(*prizes);
  // A ruleset's species patches add theirs (the hidden content's), so it need not copy this
  // section.
  if (const ruleset::Section* extra = rules.section(ruleset::SpeciesExtraSection)) {
    auto more = game::tournament::parseExtraPrizes(*extra);
    if (!more) {
      return std::unexpected{more.error()};
    }
    extraPrizes_.insert(extraPrizes_.end(), more->begin(), more->end());
  }
  auto medal = game::tournament::parseTournamentMedalRules(section);
  if (!medal) {
    return std::unexpected{medal.error()};
  }
  medalRules_ = std::move(*medal);
  arenas_.readBoard(stadium, std::move(*bracketRules));
  return {};
}

} // namespace dwe::session
