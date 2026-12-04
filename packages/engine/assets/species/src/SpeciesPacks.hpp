#pragma once

#include <SpeciesFolder.hpp>
#include <dwe/assets/file_system.hpp>

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace dwe::species {

// The list of species a player turned on, in load order, that the launcher writes next to them.
inline constexpr std::string_view SpeciesLoadOrderFile = "load_order.yaml";

// A species folder that gives no species, and why.
struct SpeciesLeftOut {
  std::string folder{};
  std::string reason{};
};

// The species installed in a folder (<data>/species/<author.name>/, apps/docs/modding/species.md),
// seen as packs: one mods pack per author, at <folder>/<author>, whose pack.yaml and table rows are
// made from the species folders (packTables) and whose digimon/<author>/<name>/ holds each folder's
// files as they are. The species are the ones load_order.yaml turns on, in its order, or every
// folder by name when there is none. A folder that does not read, or needs a species that is not
// there, gives no species and the rest still load (D11).
class SpeciesPacks {
public:
  explicit SpeciesPacks(std::filesystem::path folder, const SpeciesFolderLimits& limits = {});

  // The roots of the packs, in load order.
  [[nodiscard]] std::span<const std::filesystem::path> packRoots() const { return packRoots_; }
  [[nodiscard]] std::span<const SpeciesFolder> species() const { return species_; }
  [[nodiscard]] std::span<const SpeciesLeftOut> leftOut() const { return leftOut_; }

  // The packs' files, for the virtual file system: the folders' files are read once, here.
  [[nodiscard]] const assets::FileSystem& files() const { return files_; }

private:
  void readSpecies(std::span<const std::string> ids, const SpeciesFolderLimits& limits);
  void dropMissingDependencies();
  void addPacks();
  void addPack(std::string_view author, std::span<const SpeciesFolder* const> species);

  std::filesystem::path folder_;
  assets::DiskFileSystem disk_;
  std::vector<SpeciesFolder> species_;
  std::vector<std::int32_t> boneCounts_;
  std::vector<SpeciesLeftOut> leftOut_;
  std::vector<std::filesystem::path> packRoots_;
  assets::MemoryFileSystem files_;
};

} // namespace dwe::species
