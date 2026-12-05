#include <EvolutionCatalog.hpp>
#include <EvolutionRecord.hpp>
#include <SessionMessages.hpp>
#include <StoryAdapter.hpp>

#include <string>
#include <utility>

namespace dwe::session {

core::Result<core::YamlNode> EvolutionRecord::write() const {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return core::fail(std::string{messages::EvolutionNotRead});
  }
  // The raised forms are the story's when there is one; the section keeps a copy for saves read
  // without it.
  return game::evolution::toYaml(syncedCopy(), evolution->tables());
}

core::Result<void> EvolutionRecord::read(const core::YamlNode& state) {
  const game::evolution::Evolution* evolution = catalog_->evolution();
  if (evolution == nullptr) {
    return core::fail(std::string{messages::EvolutionNotRead});
  }
  auto read = game::evolution::fromYaml(state, evolution->tables());
  if (!read) {
    return std::unexpected{read.error()};
  }
  state_ = std::move(*read);
  evolutions_.clear();
  return {};
}

const game::evolution::EvolutionState& EvolutionRecord::synced() {
  if (story_ != nullptr) {
    state_.raised = story_->record().raisedSpecies();
  }
  return state_;
}

game::evolution::EvolutionState EvolutionRecord::syncedCopy() const {
  game::evolution::EvolutionState state = state_;
  if (story_ != nullptr) {
    state.raised = story_->record().raisedSpecies();
  }
  return state;
}

void EvolutionRecord::reset() {
  state_ = {};
  evolutions_.clear();
}

void EvolutionRecord::raise(game::evolution::Species species) {
  state_.raised.insert(species);
  if (story_ != nullptr) {
    story_->record().markRaised(species);
  }
}

void EvolutionRecord::recordApplied(const game::evolution::EvolutionResult& result) {
  game::evolution::recordEvolution(state_, result);
  raise(result.target);
}

} // namespace dwe::session
