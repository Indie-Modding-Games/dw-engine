#include <RulesetPatches.hpp>
#include <SpeciesExtra.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <type_traits>
#include <utility>

#include "InstalledEdges.hpp"

namespace dwe::ruleset {

namespace {

constexpr std::string_view PatchMovesKey = "moves";
constexpr std::string_view PatchSlotTechniquesKey = "slot_techniques";

core::Error tableError(std::string_view table, std::string_view problem) {
  return core::Error{std::format("species_extra: {}: {}", table, problem)};
}

// The first free `to` slot after the last target of a path row; past the last slot, a new one.
assets::TableReference& slotAfterLast(assets::EvolutionPathEntry& row) {
  std::size_t next = 0;
  for (std::size_t slot = 0; slot < row.to.size(); ++slot) {
    if (row.to.at(slot)) {
      next = slot + 1;
    }
  }
  if (next == row.to.size()) {
    row.to.emplace_back();
  }
  return row.to.at(next);
}

assets::EvolutionPathEntry& pathRow(assets::EvolutionTable& table, std::string_view species) {
  const auto found = std::ranges::find_if(
      table.paths, [&](const assets::EvolutionPathEntry& row) { return row.digimon == species; });
  if (found != table.paths.end()) {
    return *found;
  }
  table.paths.push_back({.digimon = std::string{species}, .index = std::nullopt});
  return table.paths.back();
}

template <typename Row>
void replaceOrAdd(std::vector<Row>& rows, Row row) {
  const auto found = std::ranges::find_if(
      rows, [&](const Row& existing) { return existing.target == row.target; });
  if (found != rows.end()) {
    row.index = found->index;
    *found = std::move(row);
  } else {
    rows.push_back(std::move(row));
  }
}

// A target after the last one, unless the row has it already.
void addTarget(assets::EvolutionPathEntry& row, const std::string& target) {
  if (std::ranges::find(row.to, std::optional<std::string>{target}) == row.to.end()) {
    slotAfterLast(row) = target;
  }
}

// A source in the first free `from` slot; past the last slot, a new one.
void addSource(assets::EvolutionPathEntry& row, std::string_view source) {
  if (std::ranges::find(row.from, std::optional<std::string>{source}) != row.from.end()) {
    return;
  }
  const auto free = std::ranges::find_if(row.from, [](const auto& slot) { return !slot; });
  if (free == row.from.end()) {
    row.from.emplace_back(std::string{source});
  } else {
    *free = std::string{source};
  }
}

} // namespace

core::Result<void> applySlotTechniques(std::span<const SlotTechnique> techniques,
                                       assets::DigimonTable& table) {
  for (const SlotTechnique& technique : techniques) {
    const auto row = std::ranges::find(table.digimon, technique.species, &assets::DigimonRow::id);
    // A table without the species (a test's stand-in, a pack's own roster) has nothing to swap.
    if (row == table.digimon.end()) {
      continue;
    }
    if (technique.slot < 0 || std::cmp_greater_equal(technique.slot, row->moves.size())) {
      return std::unexpected{tableError(
          PatchSlotTechniquesKey, std::format("{} has no move slot {}", row->id, technique.slot))};
    }
    row->moves.at(static_cast<std::size_t>(technique.slot)) = technique.move;
  }
  return {};
}

core::Result<void> applySpeciesExtra(const SpeciesExtra& extra, assets::DigimonTable& table) {
  // A copied move row is the disc's, whatever the other patches put in it.
  const assets::DigimonTable disc = table;
  for (const auto& [id, patch] : extra.species) {
    if (patch.moves.empty() && !patch.movesCopy && !patch.level) {
      continue;
    }
    const auto row = std::ranges::find(table.digimon, id, &assets::DigimonRow::id);
    if (row == table.digimon.end()) {
      return std::unexpected{tableError("digimon", std::format("no species {}", id))};
    }
    if (patch.level) {
      row->level = *patch.level;
    }
    if (patch.movesCopy) {
      const assets::DigimonRow* source = disc.find(*patch.movesCopy);
      if (source == nullptr) {
        return std::unexpected{
            tableError(PatchMovesKey, std::format("{} copies the move row of {}, which has none",
                                                  id, *patch.movesCopy))};
      }
      row->moves = source->moves;
    }
    for (const std::string& move : patch.moves) {
      if (std::ranges::find(row->moves, std::optional<std::string>{move}) != row->moves.end()) {
        continue;
      }
      const auto free = std::ranges::find_if(row->moves, [](const auto& slot) { return !slot; });
      if (free == row->moves.end()) {
        return std::unexpected{
            tableError("digimon", std::format("{} has no empty move slot for {}", id, move))};
      }
      *free = move;
    }
  }
  return {};
}

core::Result<void> applySpeciesExtra(const SpeciesExtra& extra, assets::RaiseTable& table) {
  for (const auto& [id, patch] : extra.species) {
    if (!patch.raise) {
      continue;
    }
    const assets::RaiseRow* source = table.find(patch.raise->copy);
    if (source == nullptr) {
      return std::unexpected{tableError(
          "raise", std::format("{} copies {}, which has no row", id, patch.raise->copy))};
    }
    assets::RaiseRow row = *source;
    row.digimon = id;
    row.index = std::nullopt;
    if (patch.raise->favoriteFood) {
      row.favoriteFood = patch.raise->favoriteFood;
    }
    if (patch.raise->defaultWeight) {
      row.defaultWeight = *patch.raise->defaultWeight;
    }
    if (patch.raise->energyCap) {
      row.energyCap = *patch.raise->energyCap;
    }
    if (patch.raise->energyThreshold) {
      row.energyThreshold = *patch.raise->energyThreshold;
    }
    if (patch.raise->energyUsage) {
      row.energyUsage = *patch.raise->energyUsage;
    }
    if (patch.raise->hungerTimes) {
      row.hungerTimes = *patch.raise->hungerTimes;
    }
    const auto found =
        std::ranges::find(table.raise, std::optional<std::string>{id}, &assets::RaiseRow::digimon);
    if (found != table.raise.end()) {
      row.index = found->index;
      *found = std::move(row);
    } else {
      table.raise.push_back(std::move(row));
    }
  }
  return {};
}

core::Result<void> applySpeciesExtra(const SpeciesExtra& extra, assets::EvolutionTable& table) {
  for (const auto& [id, patch] : extra.species) {
    if (patch.requirement) {
      replaceOrAdd(table.requirements, *patch.requirement);
    }
    if (patch.statsGains) {
      replaceOrAdd(table.statsGains, *patch.statsGains);
    }
    if (patch.evolvesTo) {
      assets::EvolutionPathEntry& own = pathRow(table, id);
      for (const std::string& target : *patch.evolvesTo) {
        addTarget(own, target);
      }
    }
  }
  // Copied rows after the designed ones, from the disc's rows.
  for (const auto& [id, patch] : extra.species) {
    if (!patch.statsGainsCopy) {
      continue;
    }
    const auto source = std::ranges::find(table.statsGains, patch.statsGainsCopy,
                                          &assets::EvolutionStatsGainEntry::target);
    if (source == table.statsGains.end()) {
      return std::unexpected{tableError(
          "stats_gains", std::format("{} copies {}, which has no row", id, *patch.statsGainsCopy))};
    }
    assets::EvolutionStatsGainEntry row = *source;
    row.target = id;
    row.index = std::nullopt;
    row.targetDigimon = id;
    replaceOrAdd(table.statsGains, std::move(row));
  }
  // The targets go in after every own row exists, so a new species can be a source.
  for (const auto& [id, patch] : extra.species) {
    if (!patch.evolvesFrom) {
      continue;
    }
    for (const std::string& source : *patch.evolvesFrom) {
      addTarget(pathRow(table, source), id);
      addSource(pathRow(table, id), source);
    }
  }
  return {};
}

namespace {

// The species table that says which species are installed: the table being patched when it is the
// digimon one, else the ruleset's digimon table.
template <typename Table>
core::Result<assets::DigimonTable> installedSpecies(const assets::VirtualFileSystem& vfs,
                                                    const Ruleset& ruleset, const Table& table) {
  if constexpr (std::is_same_v<Table, assets::DigimonTable>) {
    return table;
  } else {
    const assets::AssetId* id = ruleset.table("digimon");
    if (id == nullptr) {
      return core::fail(std::format("ruleset {} names no digimon table", ruleset.id()));
    }
    return assets::loadDigimonTable(vfs, *id);
  }
}

core::Result<assets::DigimonTable> parseComposed(const assets::VirtualFileSystem& vfs,
                                                 const std::string& text,
                                                 assets::DigimonTable* /*kind*/) {
  auto table = assets::parseDigimonTable(text);
  if (!table) {
    return table;
  }
  if (auto contracts = assets::requireNewSpeciesContracts(vfs, *table); !contracts) {
    return std::unexpected{contracts.error()};
  }
  return table;
}

core::Result<assets::RaiseTable> parseComposed(const assets::VirtualFileSystem& /*vfs*/,
                                               const std::string& text,
                                               assets::RaiseTable* /*kind*/) {
  return assets::parseRaiseTable(text);
}

// The table with the ruleset's table_patches, when it has some for the role.
template <typename Table>
core::Result<Table> loadWithPatches(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset,
                                    std::string_view role, const assets::AssetId& id,
                                    core::Result<Table> (*load)(const assets::VirtualFileSystem&,
                                                                const assets::AssetId&)) {
  constexpr bool Patchable =
      std::is_same_v<Table, assets::DigimonTable> || std::is_same_v<Table, assets::RaiseTable>;
  if constexpr (Patchable) {
    if (!ruleset.tablePatches(role).empty()) {
      auto composed = readRulesetTableText(vfs, ruleset, role);
      if (!composed) {
        return std::unexpected{composed.error()};
      }
      return parseComposed(vfs, composed->text, static_cast<Table*>(nullptr));
    }
  }
  return load(vfs, id);
}

template <typename Table>
core::Result<Table>
loadPatched(const assets::VirtualFileSystem& vfs, const Ruleset& ruleset, std::string_view role,
            core::Result<Table> (*load)(const assets::VirtualFileSystem&, const assets::AssetId&)) {
  const assets::AssetId* id = ruleset.table(role);
  if (id == nullptr) {
    return core::fail(std::format("ruleset {} names no {} table", ruleset.id(), role));
  }
  auto table = loadWithPatches<Table>(vfs, ruleset, role, *id, load);
  if (!table) {
    return table;
  }
  auto extra = readSpeciesExtra(ruleset);
  if (!extra) {
    return std::unexpected{extra.error()};
  }
  if (auto applied = applySpeciesExtra(*extra, *table); !applied) {
    return std::unexpected{applied.error()};
  }
  return table;
}

} // namespace

core::Result<assets::DigimonTable> loadPatchedDigimonTable(const assets::VirtualFileSystem& vfs,
                                                           const Ruleset& ruleset) {
  auto table = loadPatched<assets::DigimonTable>(vfs, ruleset, "digimon", assets::loadDigimonTable);
  if (!table) {
    return table;
  }
  // After the species patches: a row copied from one of these species keeps the row's own move,
  // as the original swaps the technique by the fighter's type alone.
  const auto techniques = readSlotTechniques(ruleset);
  if (!techniques) {
    return std::unexpected{techniques.error()};
  }
  if (auto applied = applySlotTechniques(*techniques, *table); !applied) {
    return std::unexpected{applied.error()};
  }
  return table;
}

core::Result<assets::RaiseTable> loadPatchedRaiseTable(const assets::VirtualFileSystem& vfs,
                                                       const Ruleset& ruleset) {
  return loadPatched<assets::RaiseTable>(vfs, ruleset, "raise", assets::loadRaiseTable);
}

core::Result<PatchedSpeciesTables> loadPatchedSpeciesTables(const assets::VirtualFileSystem& vfs,
                                                            const Ruleset& ruleset) {
  auto digimon = loadPatchedDigimonTable(vfs, ruleset);
  if (!digimon) {
    return std::unexpected{digimon.error()};
  }
  auto raise = loadPatchedRaiseTable(vfs, ruleset);
  if (!raise) {
    return std::unexpected{raise.error()};
  }
  return PatchedSpeciesTables{.digimon = std::move(*digimon), .raise = std::move(*raise)};
}

core::Result<assets::EvolutionTable> loadPatchedEvolutionTable(const assets::VirtualFileSystem& vfs,
                                                               const Ruleset& ruleset) {
  auto table =
      loadPatched<assets::EvolutionTable>(vfs, ruleset, "evolution", assets::loadEvolutionTable);
  if (!table) {
    return table;
  }
  if (auto added = addInstalledEdges(vfs, ruleset, *table); !added) {
    return std::unexpected{added.error()};
  }
  return table;
}

} // namespace dwe::ruleset
