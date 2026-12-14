#include <ContentId.hpp>
#include <PartnerMessages.hpp>
#include <PartnerSpecies.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesEgg.hpp>
#include <SpeciesExtra.hpp>

#include <format>
#include <functional>
#include <map>
#include <string>
#include <utility>

namespace dwe::game::partner {

namespace {

using messages::formatMessage;

constexpr auto HighestLevel = static_cast<std::int32_t>(Level::Mega);

SpeciesCare careOf(const assets::RaiseRow& raise, const assets::DigimonRow& digimon) {
  const std::int32_t level = digimon.level < 0 || digimon.level > HighestLevel ? 0 : digimon.level;
  return {.id = digimon.id,
          .level = static_cast<Level>(level),
          .hungerHours = raise.hungerTimes,
          .energyCap = raise.energyCap,
          .energyThreshold = raise.energyThreshold,
          .energyUsage = raise.energyUsage,
          .poopInterval = raise.poopTimer,
          .poopSize = raise.poopSize,
          .favoriteFood = raise.favoriteFood,
          .sleepPattern = raise.sleepCycle,
          .favoredRegion = raise.favoredRegion,
          .trainingAptitude = raise.trainingType,
          .defaultWeight = raise.defaultWeight,
          .careFree = raise.free};
}

// A species' asset, when the packs have it.
std::string speciesAsset(const assets::VirtualFileSystem& vfs, std::string_view species,
                         std::string_view leaf) {
  std::string id =
      std::format("{}/{}/{}", assets::SpeciesFolder, assets::contentAssetPath(species), leaf);
  const auto asset = assets::AssetId::parse(id);
  return asset && vfs.resolve(*asset) != nullptr ? id : std::string{};
}

RebirthEgg eggOf(const assets::VirtualFileSystem& vfs, const species::CatalogSpecies& egg) {
  const species::SpeciesDefinition& definition = egg.definition;
  const std::string id = definition.id.contentId();
  RebirthEgg made{.id = id,
                  .baby = egg.hatch.value_or(std::string{}),
                  .stats = {},
                  .shell = definition.shell.value_or(0),
                  .skin = speciesAsset(vfs, id, "egg")};
  const species::SpeciesStats& stats = definition.stats;
  made.stats[Stat::Hp] = stats.hp;
  made.stats[Stat::Mp] = stats.mp;
  made.stats[Stat::Offense] = stats.offense;
  made.stats[Stat::Defense] = stats.defense;
  made.stats[Stat::Speed] = stats.speed;
  made.stats[Stat::Brain] = stats.brains;
  return made;
}

} // namespace

const SpeciesCare* SpeciesTable::find(std::string_view id) const {
  if (const auto found = species_.find(id); found != species_.end()) {
    return &found->second;
  }
  const auto borrowed = borrowed_.find(id);
  return borrowed == borrowed_.end() ? nullptr : &borrowed->second;
}

void SpeciesTable::add(SpeciesCare species) {
  std::string id = species.id;
  species_.insert_or_assign(std::move(id), std::move(species));
}

void SpeciesTable::addBorrowed(SpeciesCare species) {
  std::string id = species.id;
  borrowed_.insert_or_assign(std::move(id), std::move(species));
}

void SpeciesTable::addEgg(RebirthEgg egg) {
  eggs_.push_back(std::move(egg));
}

core::Result<SpeciesTable> buildSpeciesTable(const assets::DigimonTable& digimon,
                                             const assets::RaiseTable& raise) {
  SpeciesTable table;
  for (const assets::RaiseRow& row : raise.raise) {
    if (!row.digimon) {
      continue;
    }
    const assets::DigimonRow* digimonRow = digimon.find(*row.digimon);
    if (digimonRow == nullptr) {
      return core::fail(formatMessage(messages::RaiseWithoutDigimon, *row.digimon));
    }
    table.add(careOf(row, *digimonRow));
  }
  // The developer's evolve makes any species with a model the partner, the enemies' and the
  // characters' too: those with no raise row care as their stand-in does.
  std::map<std::string, const assets::RaiseRow*, std::less<>> raiseOf;
  for (const assets::RaiseRow& row : raise.raise) {
    if (row.digimon) {
      raiseOf.insert_or_assign(*row.digimon, &row);
    }
  }
  const auto hasRaise = [&](const assets::DigimonRow& row) { return raiseOf.contains(row.id); };
  for (const assets::DigimonRow& row : digimon.digimon) {
    if (row.boneCount <= 0 || hasRaise(row)) {
      continue;
    }
    if (const assets::DigimonRow* standIn = assets::standInRow(digimon, row, hasRaise);
        standIn != nullptr) {
      table.addBorrowed(careOf(*raiseOf.at(standIn->id), row));
    }
  }
  return table;
}

core::Result<SpeciesTable> loadSpeciesTable(const assets::VirtualFileSystem& vfs,
                                            const ruleset::Ruleset& ruleset) {
  if (ruleset.table(DigimonTableRole) == nullptr) {
    return core::fail(formatMessage(messages::NoTableRole, ruleset.id(), DigimonTableRole));
  }
  if (ruleset.table(RaiseTableRole) == nullptr) {
    return core::fail(formatMessage(messages::NoTableRole, ruleset.id(), RaiseTableRole));
  }
  // With the ruleset's species patches (the hidden content's raise rows and moves).
  auto species = ruleset::loadPatchedSpeciesTables(vfs, ruleset);
  if (!species) {
    return std::unexpected{species.error()};
  }
  auto table = buildSpeciesTable(species->digimon, species->raise);
  auto catalog = species::SpeciesCatalog::read(vfs);
  if (!table || !catalog) {
    return !table ? table : std::unexpected{catalog.error()};
  }
  for (const species::CatalogSpecies* egg :
       species::installedEggs(*catalog, species->digimon).eggs) {
    table->addEgg(eggOf(vfs, *egg));
  }
  return table;
}

} // namespace dwe::game::partner
