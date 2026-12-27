#include "play/RulesetSpecies.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <RandomizerMapEnemies.hpp>
#include <Ruleset.hpp>
#include <SessionProgress.hpp>
#include <SpeciesBox.hpp>
#include <SpeciesExtra.hpp>
#include <WorldWeather.hpp>

#include <algorithm>
#include <iterator>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "battle_trigger.hpp"
#include "core/content/MapSpawnCheck.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {

namespace {

std::optional<assets::DigimonTable> speciesOf(const assets::VirtualFileSystem& files,
                                              session::GameSession& session) {
  auto species = speciesTable(files, session.rules().store().current());
  if (!species) {
    core::logWarning("{}",
                     core::formatMessage(messages::BattleStartFailed, species.error().message));
    return std::nullopt;
  }
  return std::move(*species);
}

// None, with a warning, when the patches do not read.
ruleset::SpeciesExtra speciesExtraOf(session::GameSession& session) {
  auto extra = ruleset::readSpeciesExtra(session.rules().store().current());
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
  auto table = ruleset::loadPatchedRaiseTable(files, session_.rules().store().current());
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

void RulesetSpecies::attachTo(FieldFeature& scene, const session::EvolutionAdapter* evolution,
                              const session::WorldWeather* weather,
                              std::span<const std::string> notWild,
                              modules::LoadReport& report) const {
  scene.parts().actors.speciesModels.attachSpeciesRadius([this](std::string_view species) {
    const auto* row = table_ ? table_->find(species) : nullptr;
    return row != nullptr ? static_cast<float>(row->radius) : 0.0F;
  });
  scene.parts().actors.speciesModels.looks().drawn = [evolution](std::string_view species) {
    return evolution != nullptr ? evolution->parts().catalog.drawnSpecies(species)
                                : std::string{species};
  };
  scene.parts().actors.speciesModelsState.tamerLook = [this] {
    return session_.progress().tamer().look;
  };
  attachShapes(scene);
  if (table_) {
    std::vector<std::string> roster = session_.rules().roster();
    std::erase_if(roster,
                  [&](const std::string& id) { return std::ranges::contains(notWild, id); });
    reportSkippedSpawns(
        spawnsWithoutSpecies(scene.field().terrain().mapId(), scene.queries().map().npcs, *table_),
        report);
    scene.parts().actors.speciesModels.attachMapNpcs(
        [this, weather, &report, pools = game::randomizer::stagePools(*table_, roster)](
            std::string_view map, std::span<assets::MapNpc> npcs) {
          reportSkippedSpawns(spawnsWithoutSpecies(map, npcs, *table_), report);
          const game::randomizer::Randomizer& randomizer = session_.rules().randomizer();
          game::randomizer::randomizeMapEnemies(randomizer, map, npcs, *table_, pools);
          const auto wild = randomizer.rules().enemies.find(map);
          if (weather != nullptr && wild != randomizer.rules().enemies.end()) {
            weather->swapWildEnemies(session_, map, npcs, wild->second, *table_);
          }
        });
  }
  scene.parts().actors.clipSounds.attachSound(
      session_.audio().sound(),
      [this](std::string_view species) { return speciesBoxOf(table(), species); });
}

void RulesetSpecies::attachShapes(FieldFeature& scene) const {
  const ruleset::SpeciesExtra extra = speciesExtraOf(session_);
  scene.parts().actors.speciesModels.attachSpeciesClips([extra](std::string_view species) {
    const ruleset::SpeciesPatch* patch = extra.find(species);
    return patch != nullptr ? ClipStandIns{patch->clips.begin(), patch->clips.end()}
                            : ClipStandIns{};
  });
  scene.parts().actors.speciesModels.attachSpeciesScale([extra](std::string_view species) {
    const ruleset::SpeciesPatch* patch = extra.find(species);
    return patch != nullptr ? patch->fieldScale.value_or(1.0F) : 1.0F;
  });
}

} // namespace dwe::app
