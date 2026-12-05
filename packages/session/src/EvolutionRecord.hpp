#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <EvolutionInputs.hpp>
#include <EvolutionResult.hpp>
#include <EvolutionState.hpp>
#include <SaveSections.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

class EvolutionCatalog;
class StoryAdapter;

// The save section of the evolution state.
inline constexpr std::string_view EvolutionSaveName = "evolution";

// The evolution state (the raised forms and what the rules remember) and the evolutions the UI has
// not shown yet, saved in their section with the module's own YAML form, by the tables' form ids.
class EvolutionRecord final : public game::save::SectionSerializer {
public:
  // The story, which owns the raised forms as triggers 0x200 + number (setDigimonRaised), must
  // outlive the record; without it (tests of the adapter alone) the state keeps them.
  EvolutionRecord(const EvolutionCatalog& catalog, StoryAdapter* story)
      : catalog_(&catalog), story_(story) {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;

  [[nodiscard]] const game::evolution::EvolutionState& state() const { return state_; }
  // The state each check reads, its raised forms taken from the story first (a script may have
  // raised one).
  const game::evolution::EvolutionState& synced();
  // A copy of the state with the story's raised forms, leaving the state as it is.
  [[nodiscard]] game::evolution::EvolutionState syncedCopy() const;
  // A new game: no state and no evolution to show.
  void reset();
  // Marks a form raised in the story and in the rules' view of it.
  void raise(game::evolution::Species species);
  // Records an applied evolution in the state and raises its form.
  void recordApplied(const game::evolution::EvolutionResult& result);
  // Keeps an applied evolution for the UI.
  void queueShown(game::evolution::EvolutionResult result) {
    evolutions_.push_back(std::move(result));
  }
  // The evolutions applied since the last call, oldest first, for the UI.
  [[nodiscard]] std::vector<game::evolution::EvolutionResult> takeEvolutions() {
    return std::exchange(evolutions_, {});
  }

private:
  const EvolutionCatalog* catalog_;
  StoryAdapter* story_;
  game::evolution::EvolutionState state_;
  std::vector<game::evolution::EvolutionResult> evolutions_;
};

} // namespace dwe::session
