#pragma once

#include <FileSystem.hpp>
#include <SpeciesFolder.hpp>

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

// A folder of species folders: the player's, or the species/ folder of a mods pack, which `pack`
// names (empty for the player's).
struct SpeciesSource {
  std::filesystem::path folder;
  std::string pack{};
};

// The species installed in a folder (<data>/species/<author.name>/, apps/docs/modding/species.md),
// seen as packs: one mods pack per author, at <folder>/<author>, whose pack.yaml and table rows are
// made from the species folders (packTables) and whose digimon/<author>/<name>/ holds each folder's
// files as they are. The species are the ones load_order.yaml turns on, in its order, or every
// folder by name when there is none. A folder that does not read, or needs a species that is not
// there, gives no species and the rest still load (D11). With several sources, they load in their
// order and a species id loads once, from the first; an author's pack needs every mods pack its
// species come in, so it mounts only with them.
class SpeciesPacks {
public:
  explicit SpeciesPacks(std::filesystem::path folder, const SpeciesFolderLimits& limits = {});
  explicit SpeciesPacks(std::span<const SpeciesSource> sources,
                        const SpeciesFolderLimits& limits = {});

  // The roots of the packs, in load order.
  [[nodiscard]] std::span<const std::filesystem::path> packRoots() const { return packRoots_; }
  [[nodiscard]] std::span<const SpeciesFolder> species() const { return species_; }
  [[nodiscard]] std::span<const SpeciesLeftOut> leftOut() const { return leftOut_; }

  // The packs' files, for the virtual file system: the folders' files are read once, here.
  [[nodiscard]] const assets::FileSystem& files() const { return files_; }

private:
  void readSource(const SpeciesSource& source, const SpeciesFolderLimits& limits);
  void dropMissingDependencies();
  void addPacks();
  void addPack(std::string_view author, std::span<const SpeciesFolder* const> species);

  assets::DiskFileSystem disk_;
  std::vector<SpeciesFolder> species_;
  std::vector<std::int32_t> boneCounts_;
  // The mods pack each species comes in, empty for the player's folder.
  std::vector<std::string> carriers_;
  std::vector<SpeciesLeftOut> leftOut_;
  std::vector<std::filesystem::path> packRoots_;
  assets::MemoryFileSystem files_;
};

} // namespace dwe::species
