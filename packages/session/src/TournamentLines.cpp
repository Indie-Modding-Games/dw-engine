#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <TournamentLines.hpp>
#include <TournamentTables.hpp>

#include <cstddef>
#include <utility>

namespace dwe::session {

std::string TournamentLines::grade(std::int32_t cup) const {
  const game::tournament::TournamentTable* table = tables_->table();
  if (table == nullptr || cup < 0 || static_cast<std::size_t>(cup) >= table->grades.size()) {
    return {};
  }
  return table->grades[static_cast<std::size_t>(cup)];
}

std::string TournamentLines::lineKey(std::int32_t line) {
  const game::tournament::ScheduleRules* schedule = tables_->scheduleRules();
  return schedule != nullptr ? sectionLineKey(schedule->linesSection, line) : std::string{};
}

std::string TournamentLines::sectionLineKey(std::int32_t section, std::int32_t line) {
  if (files_ == nullptr) {
    return {};
  }
  if (!lineTables_) {
    auto tables = readMapHeadLineTables(*files_, cache_.get());
    if (!tables) {
      core::logWarning("[port:tournament] showMapHeadTextbox (dget.c:704): {}",
                       tables.error().message);
      return {};
    }
    lineTables_ = std::move(*tables);
  }
  const auto table = lineTables_->find(section);
  const auto at = static_cast<std::size_t>(line);
  if (table == lineTables_->end() || line < 0 || at >= table->second.size()) {
    return {};
  }
  return table->second[at];
}

} // namespace dwe::session
