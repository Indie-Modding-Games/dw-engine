#include <CoreLog.hpp>
#include <PackYaml.hpp>
#include <SpeciesExtra.hpp>
#include <StoryGameOrders.hpp>
#include <TableComposition.hpp>
#include <TournamentComposition.hpp>
#include <TournamentLookups.hpp>
#include <TournamentTables.hpp>

#include <set>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using game::tournament::TournamentSectionName;

constexpr std::string_view StadiumData = "data/stadium";
constexpr std::string_view TournamentData = "data/tournaments";

struct ComposedTournaments {
  core::YamlNode document;
  std::set<std::string, std::less<>> added;
};

// data/tournaments composed from every pack that has it: a pack's cups join the base ones.
core::Result<ComposedTournaments> readTournaments(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(TournamentData);
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto composed = assets::readComposedTableText(files, *id, assets::TournamentComposition);
  if (!composed) {
    return std::unexpected{composed.error()};
  }
  auto document = core::parseYaml(composed->text);
  if (!document) {
    return std::unexpected{document.error()};
  }
  return ComposedTournaments{.document = std::move(*document),
                             .added = std::move(composed->engineNumbered)};
}

// The cups as the cup list reads them; none, with a warning, when a pack's cup is broken.
std::vector<game::collections::CupDefinition>
readCupDefinitions(const ComposedTournaments& tournaments,
                   const game::tournament::ScheduleRules& schedule) {
  auto cups = game::collections::parseCupDefinitions(tournaments.document, tournaments.added,
                                                     schedule.cycleDays);
  if (!cups) {
    core::logWarning("[collections] {}: {}", TournamentData, cups.error().message);
    return {};
  }
  return std::move(*cups);
}

// The registration's schedule and data/tournaments; none, with a warning, without the table.
core::Result<std::optional<TournamentCupTables>>
readRegistration(const assets::VirtualFileSystem& files, const ruleset::Section& section) {
  auto schedule = game::tournament::parseScheduleRules(section);
  if (!schedule) {
    return std::unexpected{schedule.error()};
  }
  auto tournaments = readTournaments(files);
  auto table =
      tournaments
          ? game::tournament::parseTournamentTable(tournaments->document)
          : core::Result<game::tournament::TournamentTable>{std::unexpected{tournaments.error()}};
  if (!table) {
    core::logWarning("[port:tournament] {} is not read ({}): no registration", TournamentData,
                     table.error().message);
    return std::optional<TournamentCupTables>{};
  }
  auto cups = readCupDefinitions(*tournaments, *schedule);
  return std::optional<TournamentCupTables>{TournamentCupTables{
      .schedule = std::move(*schedule), .table = std::move(*table), .cups = std::move(cups)}};
}

std::int32_t rulesLimitOf(const StoryValueRules& values, ScriptStat stat) {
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
      TournamentRecordLimits{.won = rulesLimitOf(*limits, ScriptStat::TournamentsWon),
                             .wins = rulesLimitOf(*limits, ScriptStat::TournamentWins),
                             .lost = rulesLimitOf(*limits, ScriptStat::TournamentsLost)}};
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
  registration_.reset();
  auto registration = readRegistration(*files_, *section);
  if (!registration) {
    return std::unexpected{registration.error()};
  }
  registration_ = std::move(*registration);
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

std::optional<std::int32_t>
TournamentTables::wonTrigger(const game::collections::CupDefinition& cup) const {
  if (cup.added || !rules_ || rules_->wonTriggerBase + cup.index == rules_->registeredTrigger) {
    return std::nullopt;
  }
  return rules_->wonTriggerBase + cup.index;
}

} // namespace dwe::session
