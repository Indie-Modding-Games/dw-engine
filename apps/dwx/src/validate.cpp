#include "validate.hpp"

#include <AssetsPak.hpp>
#include <CatalogCache.hpp>
#include <SpeciesPacks.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <cstdio>
#include <format>
#include <functional>
#include <iterator>
#include <memory>
#include <print>
#include <set>
#include <span>
#include <string>
#include <system_error>
#include <utility>

#include "dwx.hpp"
#include "validation/SpeciesFolderChecks.hpp"
#include "validation/Validator.hpp"

namespace dwe::dwx {

namespace {

// The species pack comes from the engine's own packs only, as the game makes it (GameContent).
core::Result<void> addEngineSpeciesPack(std::vector<assets::PackLocation>& locations) {
  std::vector<assets::PackLocation> engine;
  std::ranges::copy_if(locations, std::back_inserter(engine), [](const assets::PackLocation& pack) {
    return pack.origin == assets::PackOrigin::Engine;
  });
  const std::size_t before = engine.size();
  if (auto added = assets::addCatalogPack(engine); !added) {
    return std::unexpected{added.error()};
  }
  if (engine.size() > before) {
    locations.push_back(std::move(engine.back()));
  }
  return {};
}

// The species folders of the folder's packs, mounted as the game mounts a mod's (GameContent), so
// that what names one of their species finds it.
std::unique_ptr<species::SpeciesPacks>
mountPackSpecies(std::span<const assets::PackLocation> folderPacks,
                 std::vector<assets::PackLocation>& locations) {
  std::vector<const assets::PackLocation*> withSpecies;
  for (const assets::PackLocation& pack : folderPacks) {
    std::error_code error;
    if (std::filesystem::is_directory(pack.root / assets::PackSpeciesFolder, error)) {
      withSpecies.push_back(&pack);
    }
  }
  // A species pack needs the base and game packs (species::SpeciesPacks), as in the game.
  const auto isMounted = [&](std::string_view id) {
    return std::ranges::any_of(locations, [id](const assets::PackLocation& pack) {
      const auto manifest = assets::readPackManifest(pack);
      return manifest && manifest->id == id;
    });
  };
  if (withSpecies.empty() || !isMounted("base") || !isMounted("game")) {
    return nullptr;
  }
  std::vector<species::SpeciesSource> sources;
  for (const assets::PackLocation* pack : withSpecies) {
    if (auto manifest = assets::readPackManifest(*pack)) {
      sources.push_back(
          {.folder = pack->root / assets::PackSpeciesFolder, .pack = std::move(manifest->id)});
    }
  }
  if (sources.empty()) {
    return nullptr;
  }
  auto mounted = std::make_unique<species::SpeciesPacks>(sources);
  for (const std::filesystem::path& root : mounted->packRoots()) {
    locations.push_back(assets::PackLocation{.fileSystem = &mounted->files(),
                                             .root = root,
                                             .fillsGaps = false,
                                             .origin = assets::PackOrigin::Mod});
  }
  return mounted;
}

} // namespace

core::Result<ValidationReport> validatePacks(const assets::FileSystem& fileSystem,
                                             const std::filesystem::path& folder,
                                             const std::filesystem::path& schemaFolder,
                                             std::span<const std::filesystem::path> withFolders,
                                             assets::PackOrigin origin) {
  std::vector<assets::FoundPack> packs;
  for (const std::filesystem::path& with : withFolders) {
    const auto found = assets::findPacks(fileSystem, with);
    if (!found) {
      return std::unexpected{found.error()};
    }
    if (found->packs.empty()) {
      return core::fail(
          std::format("--with {} has no pack.yaml nor .pak, nor do the folders right under it",
                      assets::pathText(with)));
    }
    packs.insert(packs.end(), found->packs.begin(), found->packs.end());
  }
  const std::size_t withPackCount = packs.size();
  const auto found = assets::findPacks(fileSystem, folder);
  if (!found) {
    return std::unexpected{found.error()};
  }
  if (found->packs.empty()) {
    return core::fail(std::format("{} has no pack.yaml nor .pak, nor do the folders right under it",
                                  assets::pathText(folder)));
  }
  for (const assets::FoundPack& pack : found->packs) {
    // A pack named twice (by --with and by the folder) is mounted once.
    if (std::ranges::none_of(packs, [&](const assets::FoundPack& mounted) {
          return mounted.path.lexically_normal() == pack.path.lexically_normal();
        })) {
      packs.push_back(pack);
    }
  }
  // The archives stay open while the stack is checked. The --with packs are the engine's own, the
  // folder's have the origin asked for.
  const validation::WithoutSpeciesFolders packFiles{fileSystem};
  auto opened =
      assets::openPacks(packFiles, packs, assets::PackOrigin::Engine, assets::SpeciesTables::Leave);
  if (!opened) {
    return std::unexpected{opened.error()};
  }
  for (assets::PackLocation& location : std::span{opened->locations}.subspan(withPackCount)) {
    location.origin = origin;
  }
  if (auto species = addEngineSpeciesPack(opened->locations); !species) {
    return std::unexpected{species.error()};
  }
  const std::vector<assets::PackLocation> folderPacks{
      std::next(opened->locations.begin(), static_cast<std::ptrdiff_t>(withPackCount)),
      std::next(opened->locations.begin(), static_cast<std::ptrdiff_t>(packs.size()))};
  const std::size_t speciesFrom = opened->locations.size();
  const auto packSpecies = mountPackSpecies(folderPacks, opened->locations);
  std::set<std::string, std::less<>> speciesPackIds;
  for (const assets::PackLocation& location : std::span{opened->locations}.subspan(speciesFrom)) {
    if (auto manifest = assets::readPackManifest(location)) {
      speciesPackIds.insert(std::move(manifest->id));
    }
  }
  const auto stack = assets::VirtualFileSystem::mount(opened->locations);
  if (!stack) {
    return std::unexpected{stack.error()};
  }
  ValidationReport report =
      validation::Validator{fileSystem, *stack, schemaFolder, std::move(speciesPackIds)}.run();
  report.species = validation::checkSpeciesFolders(found->packs, report.problems);
  std::ranges::sort(report.problems);
  return report;
}

std::filesystem::path defaultSchemaFolder(const assets::FileSystem& fileSystem,
                                          const std::filesystem::path& folder) {
  std::filesystem::path normal = folder.lexically_normal();
  if (!normal.has_filename()) {
    normal = normal.parent_path();
  }
  const auto found = assets::findPacks(fileSystem, normal);
  const bool isPack =
      found && found->packs.size() == 1 && found->packs.front().path.lexically_normal() == normal;
  if (!isPack) {
    return normal / "schemas";
  }
  // A pack named by a path without a parent, such as ".", has its parent at "..".
  const std::filesystem::path parent =
      normal.has_parent_path() ? normal.parent_path() : (normal / "..").lexically_normal();
  // The engine's own packs are one folder deeper, in packages/content/packs/<id> next to
  // packages/content/schemas.
  const std::filesystem::path grandparent = (parent / "..").lexically_normal();
  for (const std::filesystem::path& candidate : {parent / "schemas", grandparent / "schemas"}) {
    if (fileSystem.fileSize(candidate / std::format("{}.schema.json", ManifestSchema))
            .has_value()) {
      return candidate;
    }
  }
  return parent / "schemas";
}

int validate(const std::filesystem::path& folder,
             const std::optional<std::filesystem::path>& schemaFolder,
             std::span<const std::filesystem::path> withFolders, assets::PackOrigin origin) {
  const assets::DiskFileSystem disk;
  const std::filesystem::path schemas = schemaFolder.value_or(defaultSchemaFolder(disk, folder));
  const auto report = validatePacks(disk, folder, schemas, withFolders, origin);
  if (!report) {
    std::println(stderr, "dwx validate: {}", report.error().message);
    return ExitFailed;
  }
  for (const ValidationProblem& problem : report->problems) {
    if (problem.line == 0) {
      std::println("{}: {}", problem.file, problem.message);
    } else {
      std::println("{}:{}:{}: {}", problem.file, problem.line, problem.column, problem.message);
    }
  }
  for (const ValidationProblem& warning : report->warnings) {
    std::println("{}:{}:{}: warning: {}", warning.file, warning.line, warning.column,
                 warning.message);
  }
  std::println(
      "{} packs, {} assets, {} documents checked against the schemas of {}, {} references, {} contracts, "
      "{} species folders: {} problems",
      report->packs, report->assets, report->documents, assets::pathText(schemas),
      report->references, report->contracts, report->species, report->problems.size());
  return report->problems.empty() ? ExitOk : ExitUnknown;
}

} // namespace dwe::dwx
