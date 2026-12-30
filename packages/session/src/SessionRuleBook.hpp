#pragma once

#include <CoreError.hpp>
#include <GameClock.hpp>
#include <GameMode.hpp>
#include <PartnerRules.hpp>
#include <Randomizer.hpp>
#include <RulesetStore.hpp>
#include <SessionRules.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

struct SessionParts;

// What the session's state is built from: the ruleset's clock and partner rules.
struct StateRules {
  ruleset::ClockRules clock;
  game::partner::PartnerRules partner;
};
core::Result<StateRules> readStateRules(const ruleset::Ruleset& current);

// What the playthrough plays by: the ruleset store and the rules read from it, the game mode, the
// randomizer, the battle system and the seed.
class SessionRuleBook {
public:
  SessionRuleBook(SessionParts& parts, ruleset::RulesetStore store);

  template <class Self>
  [[nodiscard]] auto& store(this Self& self) {
    return std::forward_like<Self&>(self.store_);
  }
  [[nodiscard]] const SessionRules& sessionRules() const;
  [[nodiscard]] const game::partner::PartnerRules& partnerRules() const;
  // The game mode the playthrough plays: the new game's (SessionDesc::modeId) or the loaded save's.
  [[nodiscard]] const std::string& mode() const;
  // The run's randomizer: inactive unless the new game turned options on, or the save has them.
  [[nodiscard]] const game::randomizer::Randomizer& randomizer() const;
  // The species of the partner's raise rows, by id: what a randomized run picks wild enemies from.
  [[nodiscard]] std::vector<std::string> roster() const;
  [[nodiscard]] std::vector<std::string> rookies() const;
  // ClassicBattle or FolderBattle; the next battle plays the one set.
  [[nodiscard]] const std::string& battleSystem() const;
  core::Result<void> setBattleSystem(std::string_view battle);
  // The options this playthrough keeps for itself, over the player's settings (GameMode::start).
  [[nodiscard]] const std::vector<game::modes::OptionPin>& ownOptions() const;
  void setOwnOptions(std::vector<game::modes::OptionPin> options);
  // The seed of every random roll of the playthrough.
  [[nodiscard]] std::uint64_t seed() const;

  // Reads the current ruleset's rules into the clock, the partner, the autosave and the systems.
  core::Result<void> read();
  // Reads the rules again after the store changed (a mod's settings, a loaded save's ruleset).
  void follow();
  // Switches to a save's ruleset, if it is another one.
  core::Result<void> select(std::string_view rulesetId);

private:
  SessionParts* parts_;
  ruleset::RulesetStore store_;
  std::uint64_t revision_ = 0;
};

} // namespace dwe::session
