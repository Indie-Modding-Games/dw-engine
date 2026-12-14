#include <CollectionsCurlingCup.hpp>

#include <algorithm>
#include <cstddef>

namespace dwe::game::collections {

namespace {

constexpr std::int32_t RolledScores = 8;

bool better(const CurlingTeamStanding& left, const CurlingTeamStanding& right) {
  if (left.won != right.won) {
    return left.won > right.won;
  }
  if (left.points != right.points) {
    return left.points > right.points;
  }
  return left.team < right.team;
}

std::size_t othersInAll(const std::vector<CurlingTeamStanding>& table) {
  const std::size_t others = table.size() - 1;
  return others * (others - 1) / 2;
}

void settleMeeting(std::vector<CurlingTeamStanding>& table, std::size_t first, std::size_t second,
                   const std::function<std::int32_t(std::int32_t)>& roll) {
  const std::int32_t firstScore = roll(RolledScores);
  const std::int32_t secondScore = roll(RolledScores);
  std::size_t winner = firstScore > secondScore ? first : second;
  if (firstScore == secondScore) {
    winner = roll(2) == 0 ? first : second;
  }
  table.at(first).points += firstScore;
  table.at(second).points += secondScore;
  if (firstScore == secondScore) {
    ++table.at(winner).points;
  }
  ++table.at(winner).won;
}

} // namespace

CurlingCupRun::CurlingCupRun(const CurlingCupRules& rules) : mode_(rules.mode) {
  const auto teams = static_cast<std::size_t>(std::max(rules.teams, 2));
  for (std::size_t team = 0; team < teams; ++team) {
    table_.push_back({.team = team, .won = 0, .points = 0});
  }
}

std::int32_t CurlingCupRun::matchesPerMeeting() const {
  return mode_ == CurlingMode::Doubles ? 2 : 1;
}

std::int32_t CurlingCupRun::matchesInAll() const {
  return static_cast<std::int32_t>(table_.size() - 1) * matchesPerMeeting();
}

std::optional<std::size_t> CurlingCupRun::dueRival() const {
  if (lost_ || rival_ >= table_.size()) {
    return std::nullopt;
  }
  return rival_;
}

void CurlingCupRun::matchOver(std::int32_t mine, std::int32_t theirs) {
  if (!dueRival()) {
    return;
  }
  ++played_;
  meeting_.mine += mine;
  meeting_.theirs += theirs;
  table_.front().points += mine;
  table_.at(rival_).points += theirs;
  if (++meeting_.leg < matchesPerMeeting()) {
    return;
  }
  const bool meetingWon = meeting_.mine > meeting_.theirs;
  ++table_.at(meetingWon ? 0 : rival_).won;
  if (!meetingWon && mode_ != CurlingMode::FreeForAll) {
    lost_ = true;
  }
  meeting_ = {};
  ++rival_;
}

void CurlingCupRun::settleOthers(const std::function<std::int32_t(std::int32_t)>& roll) {
  if (mode_ != CurlingMode::FreeForAll) {
    return;
  }
  settled_.resize(othersInAll(table_), false);
  const std::size_t meetingsDone = std::min(rival_ - 1, table_.size() - 1);
  const std::size_t due = othersInAll(table_) * meetingsDone / (table_.size() - 1);
  for (const bool restIdle : {true, false}) {
    std::size_t index = 0;
    for (std::size_t first = 1; first < table_.size(); ++first) {
      for (std::size_t second = first + 1; second < table_.size(); ++second, ++index) {
        const bool idle = first != rival_ - 1 && second != rival_ - 1;
        if (std::ranges::count(settled_, true) < static_cast<std::ptrdiff_t>(due) &&
            !settled_.at(index) && (idle || !restIdle)) {
          settleMeeting(table_, first, second, roll);
          settled_.at(index) = true;
        }
      }
    }
  }
}

bool CurlingCupRun::over() const {
  return !dueRival() &&
         (mode_ != CurlingMode::FreeForAll ||
          std::ranges::count(settled_, true) == static_cast<std::ptrdiff_t>(othersInAll(table_)));
}

bool CurlingCupRun::won() const {
  if (!over()) {
    return false;
  }
  if (mode_ != CurlingMode::FreeForAll) {
    return !lost_;
  }
  return standings().front().team == 0;
}

std::vector<CurlingTeamStanding> CurlingCupRun::standings() const {
  std::vector<CurlingTeamStanding> sorted = table_;
  std::ranges::sort(sorted, better);
  return sorted;
}

} // namespace dwe::game::collections
