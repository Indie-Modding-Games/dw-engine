#include <EvolutionMessages.hpp>
#include <EvolutionTables.hpp>
#include <Ruleset.hpp>
#include <SpeciesExtra.hpp>
#include <VirtualFileSystem.hpp>

#include <utility>

#include "tables/TableResolver.hpp"

namespace dwe::game::evolution {

namespace {

core::Result<const assets::AssetId*> tableOf(const ruleset::Ruleset& ruleset,
                                             std::string_view role) {
  const assets::AssetId* id = ruleset.table(role);
  if (id == nullptr) {
    return core::fail(messages::formatMessage(messages::NoRulesetTable, ruleset.id(), role));
  }
  return id;
}

// The item effects the ruleset names, or none when it names none (the ruleset store checks that a
// named table is in a pack).
core::Result<assets::ItemEffectTable> loadItemEffects(const assets::VirtualFileSystem& vfs,
                                                      const ruleset::Ruleset& ruleset) {
  const assets::AssetId* id = ruleset.table(ItemEffectsTableRole);
  if (id == nullptr) {
    return assets::ItemEffectTable{};
  }
  return assets::loadItemEffectTable(vfs, *id);
}

} // namespace

core::Result<EvolutionTables> EvolutionTables::build(const assets::DigimonTable& digimon,
                                                     const assets::RaiseTable& raise,
                                                     const assets::MoveTable& moves,
                                                     const assets::EvolutionTable& evolution,
                                                     const assets::ItemEffectTable& itemEffects) {
  TableResolver resolver{digimon, moves};
  EvolutionTables tables;
  tables.moves_ = moves;
  tables.catalogue_ = SpeciesCatalogue::build(digimon, raise, resolver);
  tables.references_ = StatReferences::build(evolution, resolver);
  tables.routes_ =
      EvolutionRoutes::build(digimon, evolution, itemEffects, tables.catalogue_, resolver);
  if (resolver.error()) {
    return std::unexpected{*resolver.error()};
  }
  tables.references_.findCheatReferences(digimon, tables.catalogue_);
  tables.catalogue_.borrowMoves(digimon, [&tables](Species species) {
    return tables.references_.statReference(species) != nullptr;
  });
  return tables;
}

core::Result<EvolutionTables> EvolutionTables::load(const assets::VirtualFileSystem& vfs,
                                                    const ruleset::Ruleset& ruleset) {
  auto digimonId = tableOf(ruleset, DigimonTableRole);
  auto raiseId = tableOf(ruleset, RaiseTableRole);
  auto movesId = tableOf(ruleset, MoveTableRole);
  auto evolutionId = tableOf(ruleset, EvolutionTableRole);
  for (const auto* id : {&digimonId, &raiseId, &movesId, &evolutionId}) {
    if (!*id) {
      return std::unexpected{id->error()};
    }
  }
  // The ruleset's species patches (the hidden content) go over the disc's tables.
  auto digimon = ruleset::loadPatchedDigimonTable(vfs, ruleset);
  if (!digimon) {
    return std::unexpected{digimon.error()};
  }
  auto raise = ruleset::loadPatchedRaiseTable(vfs, ruleset);
  if (!raise) {
    return std::unexpected{raise.error()};
  }
  auto moves = assets::loadMoveTable(vfs, **movesId);
  if (!moves) {
    return std::unexpected{moves.error()};
  }
  auto evolution = ruleset::loadPatchedEvolutionTable(vfs, ruleset);
  if (!evolution) {
    return std::unexpected{evolution.error()};
  }
  auto itemEffects = loadItemEffects(vfs, ruleset);
  if (!itemEffects) {
    return std::unexpected{itemEffects.error()};
  }
  auto tables = build(*digimon, *raise, *moves, *evolution, *itemEffects);
  if (!tables) {
    return tables;
  }
  auto extra = ruleset::readSpeciesExtra(ruleset);
  if (!extra) {
    return std::unexpected{extra.error()};
  }
  ruleset::pruneAbsentSpecies(*extra, *digimon);
  if (auto used = tables->useExtra(*extra); !used) {
    return std::unexpected{used.error()};
  }
  return tables;
}

core::Result<void> EvolutionTables::useExtra(const ruleset::SpeciesExtra& extra) {
  auto read = EvolutionExtra::read(extra, catalogue_);
  if (!read) {
    return std::unexpected{read.error()};
  }
  extra_ = std::move(*read);
  return {};
}

} // namespace dwe::game::evolution
