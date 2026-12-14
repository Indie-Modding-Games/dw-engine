#pragma once

#include <CollectionsCup.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

// A curling cup played as one-against-one matches of the stones game
// (apps/docs/modding/collections.md#curling-cups): team 0 is the player's, the others the rivals.
// Singles meets each rival team in one match, doubles in two whose scores add up; both end at the
// first meeting lost. Free-for-all meets every rival team once, rolls the meetings the player is
// not in and gives the cup to the top of the table: most meetings won, then most points.
namespace dwe::game::collections {

// The meeting under way: the match due in it and both teams' points so far.
struct CurlingMeeting {
  std::int32_t leg = 0;
  std::int32_t mine = 0;
  std::int32_t theirs = 0;
};

struct CurlingTeamStanding {
  std::size_t team = 0;
  std::int32_t won = 0;
  std::int32_t points = 0;
};

class CurlingCupRun {
public:
  explicit CurlingCupRun(const CurlingCupRules& rules);

  // The rival team of the match due (1 to teams - 1); none once the cup is over.
  [[nodiscard]] std::optional<std::size_t> dueRival() const;
  // The match due within the meeting: 0, or 1 for a doubles' second match.
  [[nodiscard]] std::int32_t dueLeg() const { return meeting_.leg; }
  [[nodiscard]] std::int32_t matchesPerMeeting() const;
  [[nodiscard]] std::int32_t matchesPlayed() const { return played_; }
  [[nodiscard]] std::int32_t matchesInAll() const;
  // A match's scores, the player's first.
  void matchOver(std::int32_t mine, std::int32_t theirs);
  // Free-for-all: the meetings without the player, spread over the player's meetings so the table
  // moves each round; `roll(n)` is 0 to n - 1 and rolls each meeting's scores.
  void settleOthers(const std::function<std::int32_t(std::int32_t)>& roll);
  [[nodiscard]] bool over() const;
  [[nodiscard]] bool won() const;
  // Every team, the best first.
  [[nodiscard]] std::vector<CurlingTeamStanding> standings() const;
  [[nodiscard]] std::size_t teams() const { return table_.size(); }

private:
  CurlingMode mode_;
  std::vector<CurlingTeamStanding> table_;
  std::size_t rival_ = 1;
  std::int32_t played_ = 0;
  CurlingMeeting meeting_;
  bool lost_ = false;
  std::vector<bool> settled_;
};

} // namespace dwe::game::collections
