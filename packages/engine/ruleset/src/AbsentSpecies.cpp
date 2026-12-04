#include <dwe/assets/content_id.hpp>
#include <dwe/core/log.hpp>
#include <dwe/ruleset/species_extra.hpp>

#include <algorithm>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ruleset {
namespace {

using Names = std::set<std::string, std::less<>>;

// A community species (author:name) the table lacks: a base id is never absent, the base ruleset
// naming a missing one stays an error (applySpeciesExtra).
bool absent(std::string_view id, const assets::DigimonTable& table) {
  return id.contains(assets::ContentNamespaceSeparator) && table.find(id) == nullptr;
}

void collect(std::string_view id, const assets::DigimonTable& table, Names& names) {
  if (absent(id, table)) {
    names.emplace(id);
  }
}

void collectAll(const std::optional<std::vector<std::string>>& ids,
                const assets::DigimonTable& table, Names& names) {
  for (const std::string& id : ids.value_or(std::vector<std::string>{})) {
    collect(id, table, names);
  }
}

void collectOptional(const std::optional<std::string>& id, const assets::DigimonTable& table,
                     Names& names) {
  if (id) {
    collect(*id, table, names);
  }
}

void collectPatch(std::string_view id, const SpeciesPatch& patch, const assets::DigimonTable& table,
                  Names& names) {
  collect(id, table, names);
  collectAll(patch.evolvesFrom, table, names);
  collectAll(patch.evolvesTo, table, names);
  collectOptional(patch.statsGainsCopy, table, names);
  collectOptional(patch.movesCopy, table, names);
  collectOptional(patch.effectType, table, names);
  if (patch.raise && !patch.raise->copy.empty()) {
    collect(patch.raise->copy, table, names);
  }
}

void dropNamed(std::optional<std::vector<std::string>>& ids, const Names& names) {
  if (ids) {
    std::erase_if(*ids, [&](const std::string& id) { return names.contains(id); });
  }
}

bool namesAbsent(const SpeciesPatch& patch, const Names& names) {
  const auto named = [&](const std::optional<std::string>& id) {
    return id && names.contains(*id);
  };
  return named(patch.statsGainsCopy) || named(patch.movesCopy) || named(patch.effectType) ||
         (patch.raise && names.contains(patch.raise->copy));
}

} // namespace

std::vector<std::string> absentSpecies(const SpeciesExtra& extra,
                                       const assets::DigimonTable& table) {
  Names names;
  for (const auto& [id, patch] : extra.species) {
    collectPatch(id, patch, table, names);
  }
  for (const std::string& id : extra.specialTargets) {
    collect(id, table, names);
  }
  if (extra.megaStep) {
    for (const std::string& id : extra.megaStep->mega) {
      collect(id, table, names);
    }
  }
  return {names.begin(), names.end()};
}

void pruneAbsentSpecies(SpeciesExtra& extra, const assets::DigimonTable& table) {
  const std::vector<std::string> absentIds = absentSpecies(extra, table);
  if (absentIds.empty()) {
    return;
  }
  const Names names{absentIds.begin(), absentIds.end()};
  for (const std::string& id : absentIds) {
    core::logWarning("ruleset: species {} is not installed: the rows that name it are left out",
                     id);
  }
  std::erase_if(extra.species, [&](const auto& entry) {
    return names.contains(entry.first) || namesAbsent(entry.second, names);
  });
  for (auto& [id, patch] : extra.species) {
    dropNamed(patch.evolvesFrom, names);
    dropNamed(patch.evolvesTo, names);
  }
  std::erase_if(extra.specialTargets, [&](const std::string& id) { return names.contains(id); });
  if (extra.megaStep) {
    std::erase_if(extra.megaStep->mega, [&](const std::string& id) { return names.contains(id); });
  }
}

} // namespace dwe::ruleset
