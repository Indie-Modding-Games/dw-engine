#pragma once

#include <CollectionsCup.hpp>
#include <CoreError.hpp>
#include <Ruleset.hpp>
#include <Tournament.hpp>
#include <TournamentArenas.hpp>
#include <TournamentCupExtras.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// The record's highest values (story_values: enforceStatsLimits 0x11 to 0x13).
struct TournamentRecordLimits {
  std::int32_t won = 0;
  std::int32_t wins = 0;
  std::int32_t lost = 0;
};

// The registration at the counter and the cups of data/tournaments: the base table and the cups
// with a pack's fields.
struct TournamentCupTables {
  game::tournament::ScheduleRules schedule;
  game::tournament::TournamentTable table;
  std::vector<game::collections::CupDefinition> cups;
};

// The tournaments' tables and rules as the ruleset and data/stadium give them: the cups, the
// arenas and the bracket, the registration's schedule, the extra prizes, the medal and the record's
// limits.
class TournamentTables {
public:
  explicit TournamentTables(const assets::VirtualFileSystem* files)
      : files_(files), arenas_(files) {}

  core::Result<void> read(const ruleset::Ruleset& rules);

  // Whether the ruleset has tournaments.
  [[nodiscard]] bool enabled() const { return rules_.has_value(); }
  [[nodiscard]] const game::tournament::TournamentRules* rules() const {
    return rules_ ? &*rules_ : nullptr;
  }
  // The story variable that holds the cup entered (pstat 3); 0 without rules.
  [[nodiscard]] std::int32_t cupVariable() const { return rules_ ? rules_->cupVariable : 0; }
  [[nodiscard]] const TournamentRecordLimits& limits() const { return limits_; }
  // The registration at the counter (story routine 18: dget/dget.c: initTournamentSchedule).
  [[nodiscard]] const game::tournament::ScheduleRules* scheduleRules() const {
    return registration_ ? &registration_->schedule : nullptr;
  }
  [[nodiscard]] const game::tournament::TournamentTable* table() const {
    return registration_ ? &registration_->table : nullptr;
  }
  // The ruleset's extra prizes of a cup (tournament.yaml: extra_prizes).
  [[nodiscard]] std::vector<game::tournament::ExtraPrize> extraPrizes(std::int32_t cup) const {
    return game::tournament::extraPrizesOf(extraPrizes_, cup);
  }
  // Every cup of data/tournaments with a pack's fields (the cup list's).
  [[nodiscard]] std::span<const game::collections::CupDefinition> cups() const {
    return registration_ ? std::span{registration_->cups}
                         : std::span<const game::collections::CupDefinition>{};
  }
  // The story trigger a cup's win is kept in. None for a pack's cup, nor for the base cup whose
  // trigger is the registration's own (the Beetle Cup: 15 + 22): the collections' record has those.
  [[nodiscard]] std::optional<std::int32_t>
  wonTrigger(const game::collections::CupDefinition& cup) const;
  [[nodiscard]] const game::tournament::TournamentMedalRules* medalRules() const {
    return medalRules_ ? &*medalRules_ : nullptr;
  }
  template <class Self>
  [[nodiscard]] auto& arenas(this Self& self) {
    return std::forward_like<Self&>(self.arenas_);
  }

private:
  // The cups, the arenas, the bracket, the extra prizes and the medal.
  core::Result<void> readCups(const ruleset::Ruleset& rules, const ruleset::Section& section,
                              const core::YamlNode& stadium);

  const assets::VirtualFileSystem* files_;
  std::optional<game::tournament::TournamentRules> rules_;
  TournamentRecordLimits limits_;
  TournamentArenas arenas_;
  std::optional<TournamentCupTables> registration_;
  std::vector<game::tournament::ExtraPrize> extraPrizes_;
  std::optional<game::tournament::TournamentMedalRules> medalRules_;
};

} // namespace dwe::session
