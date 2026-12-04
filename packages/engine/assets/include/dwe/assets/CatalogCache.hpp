#pragma once

#include <dwe/assets/SpeciesTablesPack.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace dwe::assets {

// The catalog cooked: the species pack's files and the hash of the species files they come from.
struct CookedCatalog {
  std::string hash{};
  PackFileTexts files{};
  // Whether they came from the cache, without reading a species folder.
  bool cached = false;
};

// The cooked catalog on disk (D12): `<folder>/<hash>/` holds the species pack's files for the
// species files whose hash it names, so the game reads a few files instead of parsing every
// folder. Installing, turning on or removing a species changes the hash, and the next start cooks
// again. Without a folder it cooks in memory every time.
class CatalogCache {
public:
  CatalogCache() = default;
  explicit CatalogCache(std::filesystem::path folder) : folder_(std::move(folder)) {}

  core::Result<CookedCatalog> cook(const VirtualFileSystem& files) const;

private:
  [[nodiscard]] core::Result<PackFileTexts> readCooked(const std::filesystem::path& entry) const;
  void writeCooked(const std::string& hash, const PackFileTexts& files) const;

  std::filesystem::path folder_;
};

// What adding the species pack did.
struct CatalogMount {
  std::string hash{};
  bool added = false;
  bool cached = false;
};

// Adds the species pack to packs about to mount: their disc species' tables, cooked (or read
// from the cache), as one more location whose file system goes to `owner`. Nothing is added when
// they have no disc species (an old extraction, a test's packs) or have the pack already.
core::Result<CatalogMount> addCatalogPack(std::vector<PackLocation>& locations,
                                          std::vector<std::unique_ptr<FileSystem>>& owner,
                                          const CatalogCache& cache = {});

// The same for opened packs, which keep the pack's file system.
core::Result<CatalogMount> addCatalogPack(OpenedPacks& opened, const CatalogCache& cache = {});

} // namespace dwe::assets
