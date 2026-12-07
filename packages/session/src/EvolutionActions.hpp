#pragma once

#include <CoreError.hpp>
#include <Evolution.hpp>
#include <EvolutionReport.hpp>
#include <EvolutionResult.hpp>

#include <optional>
#include <string_view>

namespace dwe::session {

class EvolutionCatalog;
class EvolutionHold;
class EvolutionRecord;
class EvolutionSources;
class GameSession;

// What changes the partner's form: the evolutions outside the periodic check (an item, a script,
// the developer's evolve, the way back from the virus form, a held evolution's scene), the outlook
// of the next check and the application of every evolution to the partner.
class EvolutionActions {
public:
  EvolutionActions(const EvolutionCatalog& catalog, EvolutionRecord& record, EvolutionHold& hold,
                   const EvolutionSources& sources)
      : catalog_(&catalog), record_(&record), hold_(&hold), sources_(&sources) {}

  // An evolution item used on the partner (item.c: handleEvoItems); the inventory's command calls
  // it. Whether the partner evolved.
  bool useItem(GameSession& session, std::string_view item);
  // Back from the virus form (script routine 2). Whether the partner changed.
  bool returnFromVirus(GameSession& session);
  // Into the form an event script names (script routine 10); an unknown form is an error. Whether
  // it evolved.
  core::Result<bool> evolveByScript(GameSession& session, std::string_view species);
  // The developer's evolve (the console's and the developer menu's `evolve`): as a script's, into
  // any species with a model (Evolution::evolveByCheat). An unknown form is an error. Whether it
  // evolved.
  core::Result<bool> evolveByCheat(GameSession& session, std::string_view species);
  // How the partner stands toward the targets of its chart now, with the inputs and raised forms
  // the next check would read (the evolution chart's requirements); nothing without rules or when
  // its form is not in the tables.
  [[nodiscard]] std::optional<game::evolution::EvolutionOutlook>
  outlook(const GameSession& session) const;
  // Applies the evolution that waits for its scene (EvolutionHold) and routes the partner's events
  // at once, so its Evolved reaches the scene that applied it. Whether the partner evolved.
  bool commitHeld(GameSession& session);
  // Applies the result to the partner (evl.c: EVL_applyEvolution's effects) and records it.
  // Whether the partner changed form.
  bool apply(GameSession& session, const game::evolution::EvolutionResult& result);

private:
  using IntoForm = std::optional<game::evolution::EvolutionResult> (game::evolution::Evolution::*)(
      const game::evolution::EvolutionInputs&, const game::evolution::EvolutionState&,
      game::evolution::Species) const;

  // A script's or the developer's evolution into a named form, as `into` decides it.
  core::Result<bool> evolveInto(GameSession& session, std::string_view species, IntoForm into);

  const EvolutionCatalog* catalog_;
  EvolutionRecord* record_;
  EvolutionHold* hold_;
  const EvolutionSources* sources_;
};

} // namespace dwe::session
