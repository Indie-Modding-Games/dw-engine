#include <CoreLog.hpp>
#include <EvolutionMessages.hpp>
#include <EvolutionTables.hpp>
#include <Ruleset.hpp>
#include <SpeciesExtra.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <charconv>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::evolution {

namespace {

// A reference as dwx writes it: an id, nothing, or a raw number outside the referenced table.
std::optional<std::int32_t> rawNumber(std::string_view text) {
  std::int32_t number = 0;
  const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), number);
  if (problem != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return number;
}

// Whether the Digimon table has a row whose original index is `index`.
bool hasDigimonIndex(const assets::DigimonTable& table, std::int32_t index) {
  return std::ranges::any_of(table.digimon,
                             [&](const assets::DigimonRow& row) { return row.index == index; });
}

// The species a row of the evolution table belongs to: the one it names, else its place in the
// original (a row whose Digimon is a raw number outside the table), counted from `first`; none for
// a row that has neither.
std::optional<Species> ownerOf(std::optional<Species> named, std::optional<std::int32_t> place,
                               Species first) {
  if (named) {
    return named;
  }
  if (place) {
    return *place + first;
  }
  return std::nullopt;
}

Level levelFrom(std::int32_t level) {
  if (level < static_cast<std::int32_t>(Level::None) ||
      level > static_cast<std::int32_t>(Level::Ultimate)) {
    return Level::None;
  }
  return static_cast<Level>(level);
}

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

// Resolves the references of the asset tables to indices, keeping the first problem.
class TableResolver {
public:
  TableResolver(const assets::DigimonTable& digimon, const assets::MoveTable& moves)
      : digimon_(&digimon), moves_(&moves) {}

  // A Digimon reference: nothing for none and for a raw number outside the Digimon table.
  std::optional<Species> species(const assets::TableReference& reference, std::string_view where) {
    if (!reference) {
      return std::nullopt;
    }
    if (const assets::DigimonRow* entry = digimon_->find(*reference); entry != nullptr) {
      return entry->index;
    }
    if (const auto number = rawNumber(*reference); number) {
      return hasDigimonIndex(*digimon_, *number) ? number : std::nullopt;
    }
    fail(messages::formatMessage(messages::UnknownReference, where, messages::DigimonWhat,
                                 *reference));
    return std::nullopt;
  }

  // The move of a Digimon's slot, by id. A raw number the extractor wrote is the original's move
  // with that number. An id or a number the move table lacks is an error.
  std::optional<std::string> move(const assets::TableReference& reference,
                                  std::string_view digimon) {
    if (!reference) {
      return std::nullopt;
    }
    if (const assets::MoveEntry* entry = moves_->find(*reference); entry != nullptr) {
      return entry->id;
    }
    if (const auto number = rawNumber(*reference); number) {
      if (const assets::MoveEntry* entry = moves_->findByOriginalIndex(*number); entry != nullptr) {
        return entry->id;
      }
    }
    fail(messages::formatMessage(messages::UnknownMove, DigimonTableRole, digimon, *reference));
    return std::nullopt;
  }

  void fail(std::string problem) {
    if (!error_) {
      error_ = core::Error{std::move(problem)};
    }
  }

  [[nodiscard]] const std::optional<core::Error>& error() const { return error_; }

private:
  const assets::DigimonTable* digimon_;
  const assets::MoveTable* moves_;
  std::optional<core::Error> error_;
};

Requirement requirementFrom(const assets::EvolutionRequirementEntry& row, TableResolver& resolver) {
  return {.from = resolver.species(row.digimon, EvolutionTableRole),
          .minimum = {.hp = row.hp,
                      .mp = row.mp,
                      .offense = row.offense,
                      .defense = row.defense,
                      .speed = row.speed,
                      .brains = row.brain},
          .careMistakes = row.care,
          .weight = row.weight,
          .discipline = row.discipline,
          .happiness = row.happiness,
          .battles = row.battles,
          .learnedMoves = row.techs,
          .careIsMaximum = (row.flags & CareIsMaximumFlag) != 0,
          .battlesAreMaximum = (row.flags & BattlesAreMaximumFlag) != 0};
}

std::optional<Species> modelStandIn(const assets::DigimonTable& digimon, Species species,
                                    std::span<const Species> sources) {
  if (sources.empty()) {
    return std::nullopt;
  }
  const auto nameOf = [&digimon](Species index) -> std::string_view {
    const auto row = std::ranges::find(digimon.digimon, index, &assets::DigimonRow::index);
    return row == digimon.digimon.end() ? std::string_view{} : std::string_view{row->name};
  };
  const std::string_view name = nameOf(species);
  const auto named = std::ranges::find_if(sources, [&](Species source) {
    const std::string_view sourceName = nameOf(source);
    return !sourceName.empty() && name.size() > sourceName.size() && name.ends_with(sourceName);
  });
  return named != sources.end() ? *named : sources.front();
}

// A row belongs to the Digimon it names, so a pack's new Digimon finds its rows whatever index it
// got; a row whose Digimon is a raw number outside the table keeps its place by index, as the
// original's.
std::map<Species, Requirement> requirementsOf(const assets::EvolutionTable& evolution,
                                              TableResolver& resolver) {
  std::map<Species, Requirement> requirements;
  for (const assets::EvolutionRequirementEntry& row : evolution.requirements) {
    if (const auto target =
            ownerOf(resolver.species(row.target, EvolutionTableRole), row.index, 0)) {
      requirements.insert_or_assign(*target, requirementFrom(row, resolver));
    }
  }
  return requirements;
}

std::map<Species, StatReference> statReferencesOf(const assets::EvolutionTable& evolution,
                                                  TableResolver& resolver) {
  std::map<Species, StatReference> references;
  for (const assets::EvolutionStatsGainEntry& row : evolution.statsGains) {
    const auto target = ownerOf(resolver.species(row.target, EvolutionTableRole), row.index, 0);
    if (const auto loads = resolver.species(row.targetDigimon, EvolutionTableRole);
        target && loads) {
      references.insert_or_assign(*target, StatReference{.stats = {.hp = row.hp,
                                                                   .mp = row.mp,
                                                                   .offense = row.offense,
                                                                   .defense = row.defense,
                                                                   .speed = row.speed,
                                                                   .brains = row.brains},
                                                         .loads = *loads});
    }
  }
  return references;
}

// The species of a path's references that have a model.
std::vector<Species> modelledOf(std::span<const assets::TableReference> references,
                                TableResolver& resolver, const std::set<Species>& modelled) {
  std::vector<Species> species;
  for (const assets::TableReference& reference : references) {
    if (const auto found = resolver.species(reference, EvolutionTableRole);
        found && modelled.contains(*found)) {
      species.push_back(*found);
    }
  }
  return species;
}

// The species of the table by index and by id, and the ones with a model.
struct SpeciesMaps {
  std::map<Species, SpeciesData> byIndex;
  std::map<std::string, Species, std::less<>> byId;
  std::set<Species> modelled;
};

SpeciesMaps speciesOf(const assets::DigimonTable& digimon, const assets::RaiseTable& raise,
                      TableResolver& resolver) {
  SpeciesMaps maps;
  for (const assets::DigimonRow& entry : digimon.digimon) {
    SpeciesData data{.id = entry.id,
                     .level = levelFrom(entry.level),
                     .firstSpecialty = entry.special.front(),
                     .moves = {},
                     .defaultWeight = 0};
    for (std::size_t slot = 0; slot < entry.moves.size(); ++slot) {
      data.moves.at(slot) = resolver.move(entry.moves.at(slot), entry.id);
    }
    if (const assets::RaiseRow* raised = raise.find(entry.id); raised != nullptr) {
      data.defaultWeight = raised->defaultWeight;
    }
    maps.byId.insert_or_assign(entry.id, entry.index);
    maps.byIndex.insert_or_assign(entry.index, std::move(data));
    if (entry.boneCount > 0) {
      maps.modelled.insert(entry.index);
    }
  }
  return maps;
}

// The evolution paths by owner, and the form a species without a model is drawn as.
struct PathMaps {
  std::map<Species, std::vector<Species>> paths;
  std::map<Species, Species> drawnAs;
};

// evolution.c: EVOLUTION_PATHS[currentDigimon - 1]: entry i is the chart of type i + 1.
// A target without a model is left out: evolving into it would leave nothing to draw.
PathMaps pathsOf(const assets::DigimonTable& digimon, const assets::EvolutionTable& evolution,
                 TableResolver& resolver, const std::set<Species>& modelled) {
  PathMaps maps;
  for (const assets::EvolutionPathEntry& row : evolution.paths) {
    std::vector<Species> targets = modelledOf(row.to, resolver, modelled);
    const auto owner = ownerOf(resolver.species(row.digimon, EvolutionTableRole), row.index, 1);
    if (!owner) {
      continue;
    }
    maps.paths.insert_or_assign(*owner, std::move(targets));
    if (modelled.contains(*owner)) {
      continue;
    }
    if (const auto standIn =
            modelStandIn(digimon, *owner, modelledOf(row.from, resolver, modelled))) {
      maps.drawnAs.insert_or_assign(*owner, *standIn);
    }
  }
  return maps;
}

// item.c: handleEvoItems: EVOLUTION_ITEM_TARGET, as dwx extracts it into the item effects, then the
// evolution table's own item targets.
std::map<std::string, Species, std::less<>>
itemTargetsOf(const assets::DigimonTable& digimon, const assets::EvolutionTable& evolution,
              const assets::ItemEffectTable& itemEffects, TableResolver& resolver) {
  std::map<std::string, Species, std::less<>> targets;
  for (const assets::ItemEffectEntry& row : itemEffects.effects) {
    if (row.handler != assets::ItemHandler::Evolution) {
      continue;
    }
    // A pack's own item (a row with no original number) whose form the mounted species table lacks
    // leads nowhere: the game pack's rare items name forms of the base, and a base without them
    // still loads.
    if (row.index < 0 && row.evolvesTo && digimon.find(*row.evolvesTo) == nullptr) {
      core::logWarning("{}",
                       messages::formatMessage(messages::UnknownReference, ItemEffectsTableRole,
                                               messages::DigimonWhat, *row.evolvesTo));
      continue;
    }
    if (const auto target = resolver.species(row.evolvesTo, ItemEffectsTableRole); target) {
      targets.insert_or_assign(row.item, *target);
    }
  }
  for (const assets::EvolutionItemTargetEntry& row : evolution.itemTargets) {
    const auto target = resolver.species(row.target, EvolutionTableRole);
    if (row.item && target) {
      targets.insert_or_assign(*row.item, *target);
    }
  }
  return targets;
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
  SpeciesMaps species = speciesOf(digimon, raise, resolver);
  tables.species_ = std::move(species.byIndex);
  tables.speciesById_ = std::move(species.byId);
  tables.modelled_ = std::move(species.modelled);
  tables.requirements_ = requirementsOf(evolution, resolver);
  tables.statReferences_ = statReferencesOf(evolution, resolver);
  PathMaps paths = pathsOf(digimon, evolution, resolver, tables.modelled_);
  tables.paths_ = std::move(paths.paths);
  tables.drawnAs_ = std::move(paths.drawnAs);
  tables.itemTargets_ = itemTargetsOf(digimon, evolution, itemEffects, resolver);
  if (resolver.error()) {
    return std::unexpected{*resolver.error()};
  }
  tables.borrowReferences(digimon);
  return tables;
}

void EvolutionTables::borrowReferences(const assets::DigimonTable& digimon) {
  // A partner form's own reference stands in: one whose evolution loads a known species.
  const auto hasReference = [this](const assets::DigimonRow& row) {
    const StatReference* reference = statReference(row.index);
    return levelFrom(row.level) != Level::None && reference != nullptr &&
           species(reference->loads) != nullptr;
  };
  for (const assets::DigimonRow& row : digimon.digimon) {
    if (row.boneCount <= 0 || statReferences_.contains(row.index)) {
      continue;
    }
    if (const assets::DigimonRow* standIn = assets::standInRow(digimon, row, hasReference);
        standIn != nullptr) {
      borrowedReferences_.insert_or_assign(
          row.index,
          StatReference{.stats = statReferences_.at(standIn->index).stats, .loads = row.index});
    }
    // With no move of its own it learns and equips from its stand-in's list.
    const assets::DigimonRow* mover =
        assets::listsMoves(row) ? nullptr : assets::standInRow(digimon, row, assets::listsMoves);
    if (mover != nullptr && species_.contains(row.index) && species_.contains(mover->index)) {
      species_.at(row.index).moves = species_.at(mover->index).moves;
    }
  }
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
  gates_.clear();
  megas_.clear();
  yielding_.clear();
  megaStep_ = extra.megaStep;
  const auto require = [&](std::string_view id) -> core::Result<Species> {
    if (const auto species = find(id)) {
      return *species;
    }
    return core::fail(
        messages::formatMessage(messages::UnknownForm, ruleset::SpeciesExtraSection, id));
  };
  for (const auto& [id, patch] : extra.species) {
    if (!patch.gate && !patch.yields) {
      continue;
    }
    auto species = require(id);
    if (!species) {
      return std::unexpected{species.error()};
    }
    if (patch.yields) {
      yielding_.insert(*species);
    }
    if (!patch.gate) {
      continue;
    }
    gates_.insert_or_assign(*species, *patch.gate);
  }
  if (megaStep_) {
    for (const std::string& id : megaStep_->mega) {
      auto species = require(id);
      if (!species) {
        return std::unexpected{species.error()};
      }
      megas_.insert(*species);
    }
  }
  return {};
}

const ruleset::SpeciesGate* EvolutionTables::gate(Species target) const {
  const auto found = gates_.find(target);
  return found == gates_.end() ? nullptr : &found->second;
}

const SpeciesData* EvolutionTables::species(Species species) const {
  const auto found = species_.find(species);
  return found == species_.end() ? nullptr : &found->second;
}

Level EvolutionTables::levelOf(Species species) const {
  const SpeciesData* data = this->species(species);
  return data == nullptr ? Level::None : data->level;
}

std::optional<Species> EvolutionTables::find(std::string_view id) const {
  const auto found = speciesById_.find(id);
  if (found == speciesById_.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::string_view EvolutionTables::idOf(Species species) const {
  const SpeciesData* data = this->species(species);
  return data == nullptr ? std::string_view{} : std::string_view{data->id};
}

std::vector<Species> EvolutionTables::allSpecies() const {
  std::vector<Species> all;
  all.reserve(species_.size());
  for (const auto& entry : species_) {
    all.push_back(entry.first);
  }
  return all;
}

const Requirement* EvolutionTables::requirement(Species target) const {
  const auto found = requirements_.find(target);
  return found == requirements_.end() ? nullptr : &found->second;
}

const StatReference* EvolutionTables::statReference(Species target) const {
  const auto found = statReferences_.find(target);
  return found == statReferences_.end() ? nullptr : &found->second;
}

Species EvolutionTables::drawnAs(Species species) const {
  const auto found = drawnAs_.find(species);
  return found == drawnAs_.end() ? species : found->second;
}

const StatReference* EvolutionTables::cheatReference(Species target) const {
  if (!drawable(target)) {
    return nullptr;
  }
  if (const StatReference* own = statReference(target);
      own != nullptr && species(own->loads) != nullptr) {
    return own;
  }
  const auto borrowed = borrowedReferences_.find(target);
  return borrowed == borrowedReferences_.end() ? nullptr : &borrowed->second;
}

std::vector<Species> EvolutionTables::cheatTargets() const {
  std::vector<Species> targets;
  for (const auto& [index, data] : species_) {
    if (cheatReference(index) != nullptr) {
      targets.push_back(index);
    }
  }
  return targets;
}

std::span<const Species> EvolutionTables::pathTargets(Species from) const {
  const auto found = paths_.find(from);
  if (found == paths_.end()) {
    return {};
  }
  return found->second;
}

std::optional<Species> EvolutionTables::itemTarget(std::string_view item) const {
  const auto found = itemTargets_.find(item);
  if (found == itemTargets_.end()) {
    return std::nullopt;
  }
  return found->second;
}

} // namespace dwe::game::evolution
