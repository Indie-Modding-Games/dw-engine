#include <dwe/assets/CatalogCache.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/core/log.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <system_error>
#include <vector>

namespace dwe::assets {

namespace {

constexpr std::string_view CookedManifest = "pack.yaml";

// Goes up when the cooked pack's shape changes, so an older cache entry is cooked again.
constexpr int CookedFormat = 2;

std::string entryName(std::string_view hash) {
  return std::format("{}-{}", CookedFormat, hash);
}

std::string textOf(const std::vector<std::byte>& bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

constexpr std::string_view SpeciesFileName = "/species.yaml";

// Whether a pack has a species folder, so a stack without one is not mounted twice. It lists the
// pack's root, as its mount does, so a file system that keeps listings walks it once.
bool hasSpeciesFile(const PackLocation& location) {
  const std::string folder = std::format("{}/", SpeciesFolder);
  const auto listed = location.fileSystem->listFiles(location.root);
  return listed && std::ranges::any_of(*listed, [&](std::string_view file) {
           return file.starts_with(folder) && file.ends_with(SpeciesFileName);
         });
}

} // namespace

core::Result<PackFileTexts> CatalogCache::readCooked(const std::filesystem::path& entry) const {
  const DiskFileSystem disk;
  auto listed = disk.listFiles(entry);
  if (!listed) {
    return std::unexpected{listed.error()};
  }
  PackFileTexts files;
  for (const std::string& path : *listed) {
    auto bytes = disk.readFile(entry / path);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    files.emplace(path, textOf(*bytes));
  }
  return files;
}

void CatalogCache::writeCooked(const std::string& hash, const PackFileTexts& files) const {
  std::error_code error;
  const std::filesystem::path partial = folder_ / (entryName(hash) + ".partial");
  std::filesystem::remove_all(partial, error);
  for (const auto& [path, text] : files) {
    std::filesystem::create_directories((partial / path).parent_path(), error);
    std::ofstream{partial / path, std::ios::binary} << text;
  }
  std::vector<std::filesystem::path> stale;
  for (const auto& old : std::filesystem::directory_iterator{folder_, error}) {
    if (old.path() != partial) {
      stale.push_back(old.path());
    }
  }
  for (const std::filesystem::path& old : stale) {
    std::filesystem::remove_all(old, error);
  }
  std::filesystem::rename(partial, folder_ / entryName(hash), error);
  if (error) {
    core::logWarning("the species catalog was not cached in {}: {}", folder_.string(),
                     error.message());
  }
}

core::Result<CookedCatalog> CatalogCache::cook(const VirtualFileSystem& files) const {
  const std::vector<SpeciesFileSet> found = findSpeciesFiles(files);
  auto hash = hashSpeciesFiles(files, found);
  if (!hash) {
    return std::unexpected{hash.error()};
  }
  const std::filesystem::path entry = folder_ / entryName(*hash);
  if (!folder_.empty() && std::filesystem::exists(entry / CookedManifest)) {
    if (auto cooked = readCooked(entry)) {
      return CookedCatalog{.hash = *hash, .files = std::move(*cooked), .cached = true};
    }
  }
  auto original = readOriginalSpecies(files, found);
  auto pack = original.and_then(
      [](const std::vector<OriginalSpecies>& read) { return speciesTablesPackFiles(read); });
  if (!pack) {
    return std::unexpected{pack.error()};
  }
  if (!folder_.empty() && !pack->empty()) {
    std::error_code error;
    std::filesystem::create_directories(folder_, error);
    writeCooked(*hash, *pack);
  }
  return CookedCatalog{.hash = *hash, .files = std::move(*pack), .cached = false};
}

core::Result<CatalogMount> addCatalogPack(std::vector<PackLocation>& locations,
                                          const CatalogCache& cache) {
  if (std::ranges::none_of(locations, hasSpeciesFile)) {
    return CatalogMount{};
  }
  // Packs that do not mount on their own (a test's partial stack) make no species pack; their
  // mount says why later.
  auto alone = VirtualFileSystem::mount(locations);
  if (!alone) {
    return CatalogMount{};
  }
  const auto packs = alone->packs();
  if (std::ranges::contains(packs, SpeciesTablesPackId, [](const MountedPack& pack) {
        return std::string_view{pack.manifest.id};
      })) {
    return CatalogMount{};
  }
  auto cooked = cache.cook(*alone);
  if (!cooked) {
    return std::unexpected{cooked.error()};
  }
  CatalogMount mount{
      .hash = cooked->hash, .added = !cooked->files.empty(), .cached = cooked->cached};
  if (!mount.added) {
    return mount;
  }
  auto files = std::make_shared<MemoryFileSystem>();
  const std::filesystem::path root{SpeciesTablesPackId};
  for (const auto& [path, text] : cooked->files) {
    files->addFile(root / path, std::string_view{text});
  }
  locations.push_back(PackLocation{.fileSystem = files.get(),
                                   .root = root,
                                   .fillsGaps = false,
                                   .origin = PackOrigin::Engine,
                                   .owner = files});
  return mount;
}

core::Result<CatalogMount> addCatalogPack(OpenedPacks& opened, const CatalogCache& cache) {
  return addCatalogPack(opened.locations, cache);
}

} // namespace dwe::assets
