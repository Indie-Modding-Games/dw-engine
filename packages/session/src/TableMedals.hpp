#pragma once

#include <CollectionsMedalAward.hpp>
#include <MedalAwardFacts.hpp>
#include <MedalTable.hpp>
#include <StoryMedals.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class CollectionRecord;
class GameSession;

// A tier of a medal against the count of its first award condition.
struct TierGoal {
  std::string id;
  std::int64_t count = 0;
  std::int64_t at = 1;
};

// How far a medal is: each award condition, and its tiers with the tint of the highest reached.
struct MedalGoals {
  std::vector<game::collections::AwardGoal> conditions;
  std::vector<TierGoal> tiers;
  std::string tint;
};

// A tier just reached: the medal's name and the tier's id.
struct TierNotice {
  std::string medal;
  std::string tier;
};

// The medals of data/medals that carry award conditions (a pack's medals, or a base one a pack
// gives a condition), and where every medal is held: a number below the ruleset's medal limit is
// the story's trigger, as in the original; a pack's medal past it is kept by id in the
// collections save section.
class TableMedals {
public:
  // Reads data/medals and its award lists; a medal with a broken list is left out, with a warning.
  void load(const assets::VirtualFileSystem* files);

  [[nodiscard]] bool holds(const StoryAdapter* story, const CollectionRecord* record,
                           const game::story::MedalRules& rules,
                           const assets::MedalEntry& medal) const;
  [[nodiscard]] std::int32_t heldCount(const StoryAdapter* story, const CollectionRecord* record,
                                       const game::story::MedalRules& rules) const;
  // Gives every medal whose conditions now hold, whether any was given; also climbs the medals'
  // tiers, each climb leaving a notice due.
  // A medal of an option in `optionsOff` is never given.
  bool award(StoryAdapter* story, CollectionRecord* record, const game::story::MedalRules& rules,
             const game::collections::AwardFacts& facts,
             const std::set<std::string, std::less<>>& optionsOff);
  [[nodiscard]] std::optional<TierNotice> takeTierNotice();
  void clearTierNotices() { tierNotices_.clear(); }

  [[nodiscard]] const std::optional<assets::MedalTable>& table() const { return table_; }
  // The award list of the table's medal at `medal`; none for a medal without one.
  [[nodiscard]] const game::collections::AwardConditions* conditionsOf(std::size_t medal) const;
  // How far the table's medal at `medal` is; empty for a medal without an award list.
  [[nodiscard]] MedalGoals goalsOf(std::size_t medal, const CollectionRecord* record,
                                   const game::collections::AwardFacts& facts) const;

private:
  struct Awarded {
    std::size_t medal = 0;
    game::collections::AwardConditions conditions;
  };

  void climbTiers(CollectionRecord* record, const Awarded& awarded,
                  const game::collections::AwardFacts& facts);

  std::optional<assets::MedalTable> table_;
  std::vector<Awarded> awarded_;
  std::vector<TierNotice> tierNotices_;
};

} // namespace dwe::session
