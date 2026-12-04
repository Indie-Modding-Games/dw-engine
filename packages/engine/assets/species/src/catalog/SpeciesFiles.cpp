#include "catalog/SpeciesFiles.hpp"

#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/sha1.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <ranges>

namespace dwe::species {

namespace {

constexpr std::array<std::string_view, 4> DataLeaves{"species", "evolution", "chart", "animations"};
constexpr std::string_view TextFolder = "text";

// A data file of a species folder: whose it is, and its leaf or its language.
struct FolderAsset {
  std::string folder;
  std::string leaf;
  bool text = false;
};

std::optional<FolderAsset> folderAssetOf(std::string_view asset) {
  const std::string prefix = std::format("{}/", assets::SpeciesFolder);
  if (!asset.starts_with(prefix)) {
    return std::nullopt;
  }
  std::vector<std::string> parts;
  for (const auto part : std::views::split(asset.substr(prefix.size()), '/')) {
    parts.emplace_back(part.begin(), part.end());
  }
  const std::size_t n = parts.size();
  if (n >= 3 && n <= 4 && parts[n - 2] == TextFolder) {
    const std::string folder = n == 3 ? parts[0] : std::format("{}.{}", parts[0], parts[1]);
    return FolderAsset{.folder = folder, .leaf = parts[n - 1], .text = true};
  }
  if ((n == 2 || n == 3) && std::ranges::contains(DataLeaves, parts[n - 1])) {
    const std::string folder = n == 2 ? parts[0] : std::format("{}.{}", parts[0], parts[1]);
    return FolderAsset{.folder = folder, .leaf = parts[n - 1], .text = false};
  }
  return std::nullopt;
}

std::string textOf(const std::vector<std::byte>& bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

} // namespace

std::vector<SpeciesFileSet> findSpeciesFiles(const assets::VirtualFileSystem& files) {
  std::map<std::string, SpeciesFileSet, std::less<>> sets;
  for (const assets::AssetId& asset : files.ids()) {
    const auto found = folderAssetOf(asset.str());
    if (!found) {
      continue;
    }
    auto id = SpeciesId::parse(found->folder);
    if (!id) {
      continue;
    }
    auto [set, added] = sets.try_emplace(found->folder, SpeciesFileSet{.id = *id});
    (found->text ? set->second.texts : set->second.files).insert_or_assign(found->leaf, asset);
  }
  std::vector<SpeciesFileSet> species;
  for (auto& [folder, set] : sets) {
    const auto leaf = set.files.find("species");
    if (leaf == set.files.end()) {
      continue;
    }
    const assets::MountedPack& pack = files.packOf(files.sources(leaf->second).back());
    if (set.id.isOriginal() && pack.origin != assets::PackOrigin::Engine) {
      continue;
    }
    set.pack = static_cast<std::size_t>(&pack - files.packs().data());
    species.push_back(std::move(set));
  }
  std::ranges::stable_sort(species, {}, &SpeciesFileSet::pack);
  return species;
}

core::Result<std::optional<std::string>> readSpeciesFile(const assets::VirtualFileSystem& files,
                                                         const SpeciesFileSet& set,
                                                         std::string_view leaf) {
  const auto found = set.files.find(leaf);
  if (found == set.files.end()) {
    return std::nullopt;
  }
  return files.read(found->second).transform([](const std::vector<std::byte>& bytes) {
    return std::optional{textOf(bytes)};
  });
}

core::Result<std::string> hashSpeciesFiles(const assets::VirtualFileSystem& files,
                                           std::span<const SpeciesFileSet> species) {
  std::string hashed;
  for (const SpeciesFileSet& set : species) {
    for (const auto* group : {&set.files, &set.texts}) {
      for (const auto& [leaf, asset] : *group) {
        auto bytes = files.read(asset);
        if (!bytes) {
          return std::unexpected{bytes.error()};
        }
        hashed += std::format("{}\n{}\n", asset.str(), bytes->size());
        hashed += textOf(*bytes);
      }
    }
  }
  return core::toHex(core::sha1(std::as_bytes(std::span{hashed})));
}

} // namespace dwe::species
