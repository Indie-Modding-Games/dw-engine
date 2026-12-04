#include <CatalogCache.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/core/log.hpp>

#include <algorithm>
#include <fstream>
#include <system_error>
#include <vector>

#include "catalog/SpeciesFiles.hpp"

namespace dwe::species {

namespace {

constexpr std::string_view CookedManifest = "pack.yaml";

std::string textOf(const std::vector<std::byte>& bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

} // namespace

core::Result<CatalogPackFiles> CatalogCache::readCooked(const std::filesystem::path& entry) const {
  const assets::DiskFileSystem disk;
  auto listed = disk.listFiles(entry);
  if (!listed) {
    return std::unexpected{listed.error()};
  }
  CatalogPackFiles files;
  for (const std::string& path : *listed) {
    auto bytes = disk.readFile(entry / path);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    files.emplace(path, textOf(*bytes));
  }
  return files;
}

void CatalogCache::writeCooked(const std::string& hash, const CatalogPackFiles& files) const {
  std::error_code error;
  const std::filesystem::path partial = folder_ / (hash + ".partial");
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
  std::filesystem::rename(partial, folder_ / hash, error);
  if (error) {
    core::logWarning("the species catalog was not cached in {}: {}", folder_.string(),
                     error.message());
  }
}

core::Result<CookedCatalog> CatalogCache::cook(const assets::VirtualFileSystem& files) const {
  const std::vector<SpeciesFileSet> found = findSpeciesFiles(files);
  auto hash = hashSpeciesFiles(files, found);
  if (!hash) {
    return std::unexpected{hash.error()};
  }
  const std::filesystem::path entry = folder_ / *hash;
  if (!folder_.empty() && std::filesystem::exists(entry / CookedManifest)) {
    if (auto cooked = readCooked(entry)) {
      return CookedCatalog{.hash = *hash, .files = std::move(*cooked), .cached = true};
    }
  }
  auto catalog = SpeciesCatalog::read(files);
  auto pack = catalog.and_then([](const SpeciesCatalog& read) { return catalogPackFiles(read); });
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

core::Result<CatalogMount> addCatalogPack(assets::OpenedPacks& opened, const CatalogCache& cache) {
  auto alone = assets::VirtualFileSystem::mount(opened.locations);
  if (!alone) {
    return std::unexpected{alone.error()};
  }
  const auto packs = alone->packs();
  if (std::ranges::contains(packs, CatalogPackId, [](const assets::MountedPack& pack) {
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
  auto files = std::make_unique<assets::MemoryFileSystem>();
  const std::filesystem::path root{CatalogPackId};
  for (const auto& [path, text] : cooked->files) {
    files->addFile(root / path, std::string_view{text});
  }
  opened.locations.push_back(assets::PackLocation{.fileSystem = files.get(),
                                                  .root = root,
                                                  .fillsGaps = false,
                                                  .origin = assets::PackOrigin::Engine});
  opened.generated.push_back(std::move(files));
  return mount;
}

} // namespace dwe::species
