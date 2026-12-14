#pragma once

#include <CoreError.hpp>
#include <PartnerState.hpp>
#include <Ruleset.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

// The ruleset section of the earned evolutions (an engine improvement a pack adds; without the
// section nothing changes): apps/docs/modules/game/evolution.md, «Earned evolutions».
inline constexpr std::string_view EarnedEvolutionsSection = "earned_evolutions";

// What gives the chance.
enum class EarnedTrigger : std::uint8_t {
  LostLife,
};

// On `on`, a partner of one of the `from` forms (any form when empty) whose stats reach
// `minStats` (each 0 unless the rule names it) becomes `to` with `chancePercent` in 100.
struct EarnedEvolution {
  EarnedTrigger on = EarnedTrigger::LostLife;
  std::vector<std::string> from;
  std::int32_t chancePercent = 0;
  std::string to;
  game::partner::StatBlock minStats;
};

// Reads the earned_evolutions section; errors name the file and line.
core::Result<std::vector<EarnedEvolution>> readEarnedEvolutions(const ruleset::Section& section);

// The form the first rule for this trigger and form that hits its roll gives, in the section's
// order; each matching rule rolls (Random::chance) until one hits.
[[nodiscard]] std::optional<std::string> earnedTarget(std::span<const EarnedEvolution> rules,
                                                      EarnedTrigger trigger,
                                                      std::string_view species,
                                                      const game::partner::StatBlock& stats,
                                                      ruleset::Random& random);

class EarnedEvolutions {
public:
  // Reads the section; without one there are no earned evolutions.
  core::Result<void> read(const ruleset::Ruleset& rules);
  [[nodiscard]] std::optional<std::string> target(EarnedTrigger trigger, std::string_view species,
                                                  const game::partner::StatBlock& stats,
                                                  ruleset::Random& random) const {
    return earnedTarget(rules_, trigger, species, stats, random);
  }
  [[nodiscard]] std::span<const EarnedEvolution> rules() const { return rules_; }

private:
  std::vector<EarnedEvolution> rules_;
};

} // namespace dwe::session
