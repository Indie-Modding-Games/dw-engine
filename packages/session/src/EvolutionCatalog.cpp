#include <CoreLog.hpp>
#include <EvolutionCatalog.hpp>
#include <EvolutionMega.hpp>
#include <EvolutionStrategies.hpp>
#include <Randomizer.hpp>
#include <Ruleset.hpp>
#include <SessionMessages.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using game::evolution::EvolutionTables;
using messages::formatMessage;

using StagePools = std::map<game::evolution::Level, std::vector<std::string>>;

// The rules of the evolution section with its selection and scoring strategies, on the tables.
core::Result<game::evolution::Evolution> buildEvolution(const ruleset::Ruleset& rules,
                                                        const EvolutionTables& tables) {
  auto section = rules.requireSection(game::evolution::EvolutionSection);
  if (!section) {
    return std::unexpected{section.error()};
  }
  auto evolutionRules = game::evolution::readEvolutionRules(rules);
  if (!evolutionRules) {
    return std::unexpected{evolutionRules.error()};
  }
  auto selection =
      game::evolution::selectionStrategies().create(**section, game::evolution::SelectionKey);
  if (!selection) {
    return std::unexpected{selection.error()};
  }
  auto scoring =
      game::evolution::scoringStrategies().create(**section, game::evolution::ScoringKey);
  if (!scoring) {
    return std::unexpected{scoring.error()};
  }
  return game::evolution::Evolution::create(std::move(*evolutionRules), tables,
                                            std::move(*selection), std::move(*scoring));
}

// Each stage's chart targets with stats and no mega form, sorted and unique: the randomizer's
// pools.
StagePools stagePoolsOf(const EvolutionTables& tables) {
  StagePools pools;
  for (const game::evolution::Species from : tables.allSpecies()) {
    for (const game::evolution::Species target : tables.pathTargets(from)) {
      if (!game::evolution::isMega(tables, target) && tables.statReference(target) != nullptr) {
        pools[tables.levelOf(target)].emplace_back(tables.idOf(target));
      }
    }
  }
  for (auto& [level, pool] : pools) {
    std::ranges::sort(pool);
    const auto [first, last] = std::ranges::unique(pool);
    pool.erase(first, last);
  }
  return pools;
}

// Warns of each map a special rule asks for that is no map of data/maps: that rule never holds
// (dwx validate reports it too).
void warnUnknownMaps(const assets::MapTable& maps, const game::evolution::SpecialRules& specials) {
  for (const auto* rules : {&specials.wakeUp, &specials.praiseScold}) {
    for (const game::evolution::SpecialRule& rule : *rules) {
      for (const game::evolution::SpecialRequirement& need : rule.requirements) {
        if (need.field == game::evolution::SpecialField::Map && maps.find(need.mapId) == nullptr) {
          core::logWarning("{}",
                           formatMessage(messages::UnknownEvolutionMap, rule.target, need.mapId));
        }
      }
    }
  }
}

} // namespace

EvolutionCatalog::EvolutionCatalog(const assets::VirtualFileSystem* files,
                                   std::optional<game::evolution::EvolutionTables> tables)
    : files_(files), tables_(std::move(tables)) {}

core::Result<void> EvolutionCatalog::read(const ruleset::Ruleset& rules) {
  // Tables read from the packs follow the ruleset: another ruleset patches them otherwise (its
  // species_extra, mega_step and all_species sections).
  const bool otherRuleset = tablesRuleset_ && *tablesRuleset_ != rules.id();
  if (!tables_ || (otherRuleset && files_ != nullptr)) {
    if (files_ == nullptr) {
      return core::fail(std::string{messages::EvolutionNeedsTables});
    }
    auto tables = EvolutionTables::load(*files_, rules);
    if (!tables) {
      return std::unexpected{tables.error()};
    }
    tables_ = std::move(*tables);
    tablesRuleset_ = rules.id();
  }
  auto built = buildEvolution(rules, *tables_);
  if (!built) {
    return std::unexpected{built.error()};
  }
  game::evolution::Evolution& evolution = evolution_.emplace(std::move(*built));
  stagePools_ = stagePoolsOf(evolution.tables());
  mapEvolutions();
  if (!maps_ && files_ != nullptr) {
    // Packs without a map table (tests' stand-in packs) leave the map unknown to the rules.
    if (auto maps = assets::loadMapTable(*files_); maps) {
      maps_ = std::move(*maps);
    }
  }
  if (maps_) {
    warnUnknownMaps(*maps_, evolution.rules().specials);
  }
  return {};
}

std::string EvolutionCatalog::evolutionMap(std::string_view map) const {
  const assets::MapEntry* entry = maps_ ? maps_->find(map) : nullptr;
  return entry != nullptr && !entry->evolvesAs.empty() ? entry->evolvesAs : std::string{map};
}

void EvolutionCatalog::bindRandomizer(const game::randomizer::Randomizer& randomizer) {
  randomizer_ = &randomizer;
  mapEvolutions();
}

void EvolutionCatalog::mapEvolutions() {
  if (!evolution_) {
    return;
  }
  if (randomizer_ == nullptr || !randomizer_->settings().evolutions) {
    evolution_->mapNaturalTargets({});
    return;
  }
  evolution_->mapNaturalTargets([this](auto from, auto target) {
    const EvolutionTables& chart = evolution_->tables();
    const auto pool = stagePools_.find(chart.levelOf(target));
    if (pool == stagePools_.end()) {
      return target;
    }
    const auto picked = randomizer_->evolution(chart.idOf(from), chart.idOf(target), pool->second);
    return picked ? chart.find(*picked).value_or(target) : target;
  });
}

std::vector<std::string> EvolutionCatalog::cheatTargets() const {
  std::vector<std::string> ids;
  if (!evolution_) {
    return ids;
  }
  const EvolutionTables& tables = evolution_->tables();
  for (const game::evolution::Species target : tables.references().cheatTargets()) {
    ids.emplace_back(tables.idOf(target));
  }
  return ids;
}

std::string EvolutionCatalog::drawnSpecies(std::string_view species) const {
  if (!evolution_) {
    return std::string{species};
  }
  const EvolutionTables& tables = evolution_->tables();
  const auto found = tables.find(species);
  return found ? std::string{tables.idOf(tables.routes().drawnAs(*found))} : std::string{species};
}

game::evolution::Level EvolutionCatalog::levelOf(std::string_view species) const {
  if (!evolution_) {
    return game::evolution::Level::None;
  }
  const auto found = evolution_->tables().find(species);
  return found ? evolution_->tables().levelOf(*found) : game::evolution::Level::None;
}

std::optional<game::evolution::Level>
EvolutionCatalog::itemTargetLevel(std::string_view item) const {
  if (!evolution_) {
    return std::nullopt;
  }
  const auto target = evolution_->tables().itemTarget(item);
  if (!target) {
    return std::nullopt;
  }
  return evolution_->tables().levelOf(*target);
}

} // namespace dwe::session
