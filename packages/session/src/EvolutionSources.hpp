#pragma once

#include <EvolutionInputs.hpp>
#include <EvolutionResult.hpp>

#include <functional>
#include <optional>
#include <utility>

namespace dwe::session {

class BattleAdapter;
class EvolutionCatalog;
class GameSession;
class StoryAdapter;
class TournamentAdapter;

// Whether an event script runs when the rules are asked (IS_SCRIPT_PAUSED is 1 while none does):
// only the script routines (back from the virus form, a script's evolution) run inside one.
inline constexpr bool NoScriptRunning = false;
inline constexpr bool ScriptRunning = true;

// What the evolution checks read besides the partner (docs/reference/evolution.md): the
// learned moves, the cups won, the story's triggers and script, the field's time-of-day fade; and
// the inputs the rules read, built from them and the partner.
class EvolutionSources {
public:
  // The story must outlive the sources; without it no trigger is set and no script runs.
  EvolutionSources(const EvolutionCatalog& catalog, const StoryAdapter* story)
      : catalog_(&catalog), story_(story) {}

  // Where the partner's moves are: the session's battle adapter, which owns them and must outlive
  // the evolution adapter. The battle adapter is built after it (it needs the inventory, which
  // needs the evolution), so it comes in here. The requirements read the learned moves from it and
  // an evolution gives it the new form's moves. Without it the requirements see no learned moves.
  void setMoveSource(BattleAdapter& battle) { battle_ = &battle; }
  // Whether the field's palette fades between times of day now (map.c: isInDaytimeTransition is
  // its opposite): partner_impl.c: tickConditions checks no evolution meanwhile. Unset, it never
  // does.
  void setDaytimeFade(std::function<bool()> fading) { daytimeFade_ = std::move(fading); }
  // The cups won, for a species' cup gate (the hidden content): the session's tournament adapter,
  // built later, which must outlive the evolution adapter. Without it a cup gate is open.
  void setCupSource(const TournamentAdapter& tournament) { tournament_ = &tournament; }

  [[nodiscard]] bool daytimeFading() const { return daytimeFade_ && daytimeFade_(); }
  // IS_SCRIPT_PAUSED's opposite: whether a story script runs now.
  [[nodiscard]] bool scriptRunning() const;
  // What the rules read of the partner now, or nothing when its form is not in the tables.
  [[nodiscard]] std::optional<game::evolution::EvolutionInputs> inputsOf(const GameSession& session,
                                                                         bool scriptRunning) const;
  // A loaded partner without techniques gets one (BattleMoveBook::teachWithoutTechniques).
  void teachWithoutTechniques(const GameSession& session) const;
  // Gives the battle adapter the new form's moves, when there is one.
  void evolveMoves(const game::evolution::EvolutionResult& result) const;

private:
  const EvolutionCatalog* catalog_;
  const StoryAdapter* story_;
  BattleAdapter* battle_ = nullptr;
  const TournamentAdapter* tournament_ = nullptr;
  std::function<bool()> daytimeFade_;
};

} // namespace dwe::session
