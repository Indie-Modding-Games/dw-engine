#include "MountReport.hpp"

#include <FileSystem.hpp>
#include <Ruleset.hpp>
#include <SpeciesExtra.hpp>
#include <SpeciesLoadReport.hpp>

#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "EssentialContent.hpp"
#include "MapSpawnCheck.hpp"
#include "ModProbe.hpp"

namespace dwe::app {
namespace {

void reportSpecies(const content::GameContent& content, modules::LoadReport& report) {
  if (content.installedSpecies() == nullptr) {
    return;
  }
  using Kind = species::CatalogNoteKind;
  for (const species::CatalogNote& note :
       species::speciesLoadNotes(*content.installedSpecies(), content.files())) {
    switch (note.kind) {
    case Kind::Pruned:
      report.add(modules::Reference::EvolutionEdge, note.what, note.why);
      break;
    case Kind::Disabled:
      report.add(modules::Reference::Species, note.what, note.why);
      break;
    case Kind::Conflict:
      report.conflict(modules::Reference::EvolutionEdge, note.what, note.why);
      break;
    case Kind::Fallback:
      report.add(modules::Reference::PartnerSpecies, note.what, note.why);
      break;
    case Kind::Sound:
      report.add(modules::Reference::SpeciesSound, note.what, note.why);
      break;
    }
  }
}

// The community species a ruleset names that are not installed.
std::vector<std::string> absentIn(const assets::VirtualFileSystem& files, std::string_view id) {
  auto rules = ruleset::loadRuleset(files, id);
  if (!rules) {
    return {};
  }
  auto extra = ruleset::readSpeciesExtra(*rules);
  auto table = ruleset::loadPatchedDigimonTable(files, *rules);
  if (!extra || !table) {
    return {};
  }
  return ruleset::absentSpecies(*extra, *table);
}

// The species a mod's ruleset names that are not installed: their rows are left out
// (ruleset::pruneAbsentSpecies). Only a mod can name a community species.
void reportRulesetSpecies(const assets::VirtualFileSystem& files, modules::LoadReport& report) {
  for (const std::string& id : rulesetsModsTouch(files)) {
    for (const std::string& species : absentIn(files, id)) {
      report.add(modules::Reference::RulesetSpecies, std::format("ruleset {}: {}", id, species),
                 "the species is not installed");
    }
  }
}

void reportSpawns(const assets::VirtualFileSystem& files, modules::LoadReport& report) {
  for (const SkippedSpawn& spawn : modSpawnsWithoutSpecies(files)) {
    report.add(modules::Reference::MapSpawn, std::format("map {} slot {}", spawn.map, spawn.slot),
               std::format("species {} is not installed", spawn.species));
  }
}

} // namespace

void reportMount(const content::GameContent& content, modules::LoadReport& report,
                 bool withEssentials) {
  for (const content::SkippedMod& mod : content.skippedMods()) {
    report.add(modules::Reference::Mod, assets::pathText(mod.path), mod.reason);
  }
  for (const content::LeftOutUiAddonArchive& archive : content.leftOutUiAddonArchives()) {
    if (!archive.shadowed) {
      report.add(modules::Reference::UiAddon, archive.folder, archive.reason);
    }
  }
  reportSpecies(content, report);
  reportRulesetSpecies(content.files(), report);
  reportSpawns(content.files(), report);
  if (withEssentials) {
    for (const EssentialSpecies& essential : essentialSpecies(content.files())) {
      report.essential(essential.species, std::format("named by {}", essential.namedBy));
    }
  }
}

} // namespace dwe::app
