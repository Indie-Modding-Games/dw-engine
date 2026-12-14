#pragma once

#include <CollectionsMedalAward.hpp>
#include <StoryMedals.hpp>

#include <functional>
#include <string>

namespace dwe::session {

class BattleAdapter;
class CardsAdapter;
class GameSession;
class InventoryAdapter;
class StoryAdapter;
class TournamentAdapter;

struct MedalAwardSources {
  StoryAdapter* story = nullptr;
  const BattleAdapter* battle = nullptr;
  const InventoryAdapter* inventory = nullptr;
  const CardsAdapter* cards = nullptr;
  const TournamentAdapter* tournament = nullptr;
};

// What a pack medal's award conditions read, from the session's systems. Without an `end`, a
// range ends where the ruleset's matching base medal condition ends.
class MedalAwardFacts final : public game::collections::AwardFacts {
public:
  MedalAwardFacts(const GameSession& session, const MedalAwardSources& sources,
                  const game::story::MedalRules& rules, std::function<std::int64_t()> medalsHeld,
                  std::string difficulty);

  [[nodiscard]] bool holds(game::collections::AwardKind kind, std::int32_t number) const override;
  [[nodiscard]] std::int32_t rangeEnd(game::collections::AwardKind kind) const override;
  [[nodiscard]] std::int64_t number(game::collections::AwardKind kind) const override;
  [[nodiscard]] std::int64_t stat(game::collections::AwardStat stat) const override;
  [[nodiscard]] std::int64_t variable(std::int32_t variable) const override;
  [[nodiscard]] bool trigger(std::int32_t trigger) const override;
  [[nodiscard]] bool cupWon(std::string_view cup) const override;
  [[nodiscard]] bool gameCleared() const override;
  [[nodiscard]] std::string difficulty() const override { return difficulty_; }

private:
  const GameSession* session_;
  MedalAwardSources sources_;
  const game::story::MedalRules* rules_;
  std::function<std::int64_t()> medalsHeld_;
  std::string difficulty_;
};

} // namespace dwe::session
