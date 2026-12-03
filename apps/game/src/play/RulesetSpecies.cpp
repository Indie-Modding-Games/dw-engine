#include "play/RulesetSpecies.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/randomizer/map_enemies.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/ruleset/species_extra.hpp>
#include <dwe/session/evolution_adapter.hpp>
#include <dwe/session/game_session.hpp>

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "battle_trigger.hpp"
#include "field_scene.hpp"
#include "messages.hpp"

namespace dwe::app {

namespace {

std::optional<assets::DigimonTable> speciesOf(const assets::VirtualFileSystem& files,
                                              session::GameSession& session) {
  auto species = speciesTable(files, session.rules().current());
  if (!species) {
    core::logWarning("{}",
                     core::formatMessage(messages::BattleStartFailed, species.error().message));
    return std::nullopt;
  }
  return std::move(*species);
}

// None, with a warning, when the patches do not read.
ruleset::SpeciesExtra speciesExtraOf(session::GameSession& session) {
  auto extra = ruleset::readSpeciesExtra(session.rules().current());
  if (!extra) {
    core::logWarning("species patches: {}", extra.error().message);
    return {};
  }
  return std::move(*extra);
}

} // namespace

RulesetSpecies::RulesetSpecies(const assets::VirtualFileSystem& files,
                               session::GameSession& session)
    : session_{session}, table_{speciesOf(files, session)} {}

core::Result<assets::RaiseTable>
RulesetSpecies::raiseTable(const assets::VirtualFileSystem& files) const {
  auto table = ruleset::loadPatchedRaiseTable(files, session_.rules().current());
  if (!table || !table_) {
    return table;
  }
  // The developer's evolve makes any species with a model the partner: one with no row is placed
  // as its stand-in is (assets::standInRow), as it cares as that one does (game/partner).
  const auto hasRow = [&](const assets::DigimonRow& row) { return table->find(row.id) != nullptr; };
  std::vector<assets::RaiseRow> borrowed;
  for (const assets::DigimonRow& row : table_->digimon) {
    if (row.boneCount <= 0 || hasRow(row)) {
      continue;
    }
    if (const assets::DigimonRow* standIn = assets::standInRow(*table_, row, hasRow);
        standIn != nullptr) {
      assets::RaiseRow copy = *table->find(standIn->id);
      copy.digimon = row.id;
      copy.index.reset();
      borrowed.push_back(std::move(copy));
    }
  }
  std::ranges::move(borrowed, std::back_inserter(table->raise));
  return table;
}

float RulesetSpecies::scale(std::string_view species) const {
  const ruleset::SpeciesExtra extra = speciesExtraOf(session_);
  const ruleset::SpeciesPatch* patch = extra.find(species);
  return patch != nullptr ? patch->fieldScale.value_or(1.0F) : 1.0F;
}

void RulesetSpecies::attachTo(FieldScene& scene, const session::EvolutionAdapter* evolution) const {
  scene.attachSpeciesRadius([this](std::string_view species) {
    const auto* row = table_ ? table_->find(species) : nullptr;
    return row != nullptr ? static_cast<float>(row->radius) : 0.0F;
  });
  scene.attachDrawnSpecies([evolution](std::string_view species) {
    return evolution != nullptr ? evolution->drawnSpecies(species) : std::string{species};
  });
  attachShapes(scene);
  if (table_) {
    scene.attachMapNpcs([this, pools = game::randomizer::stagePools(*table_, session_.roster())](
                            std::string_view map, std::span<assets::MapNpc> npcs) {
      game::randomizer::randomizeMapEnemies(session_.randomizer(), map, npcs, *table_, pools);
    });
  }
  scene.attachSound(session_.sound(), [this](std::string_view species) {
    const auto* row = table_ ? table_->find(species) : nullptr;
    return row != nullptr
               ? std::optional{FieldScene::SpeciesBox{.radius = static_cast<float>(row->radius),
                                                      .height = static_cast<float>(row->height)}}
               : std::nullopt;
  });
}

void RulesetSpecies::attachShapes(FieldScene& scene) const {
  const ruleset::SpeciesExtra extra = speciesExtraOf(session_);
  scene.attachSpeciesClips([extra](std::string_view species) {
    const ruleset::SpeciesPatch* patch = extra.find(species);
    return patch != nullptr ? FieldScene::ClipStandIns{patch->clips.begin(), patch->clips.end()}
                            : FieldScene::ClipStandIns{};
  });
  scene.attachSpeciesScale([extra](std::string_view species) {
    const ruleset::SpeciesPatch* patch = extra.find(species);
    return patch != nullptr ? patch->fieldScale.value_or(1.0F) : 1.0F;
  });
}

} // namespace dwe::app
