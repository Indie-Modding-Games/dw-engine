#include <CoreLog.hpp>
#include <SpeciesPacks.hpp>
#include <SpeciesSounds.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <span>
#include <thread>
#include <utility>

#include "packs/LoadOrder.hpp"
#include "packs/PackTables.hpp"

namespace dwe::species {

namespace {

std::string packTextOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// The first species `folder` needs that is not among `installed`.
const SpeciesId* missingDependency(const SpeciesFolder& folder,
                                   std::span<const SpeciesFolder> installed) {
  const auto isInstalled = [&](const SpeciesId& needed) {
    return std::ranges::contains(installed, needed, &SpeciesFolder::id);
  };
  const auto& needs = folder.definition().dependencies;
  const auto missing = std::ranges::find_if_not(needs, isInstalled);
  return missing != needs.end() ? &*missing : nullptr;
}

struct ReadSpecies {
  SpeciesFolder folder;
  std::int32_t bones = 0;
};

core::Result<ReadSpecies> readSpecies(const assets::FileSystem& files,
                                      const std::filesystem::path& root,
                                      const SpeciesFolderLimits& limits) {
  auto folder = SpeciesFolder::read(files, root, limits);
  if (!folder) {
    return std::unexpected{folder.error()};
  }
  if (folder->definition().egg()) {
    return ReadSpecies{.folder = std::move(*folder)};
  }
  const auto bones = files.readFile(root / "contract.yaml").and_then([](const auto& bytes) {
    return contractBoneCount(packTextOf(bytes));
  });
  if (!bones) {
    return std::unexpected{bones.error()};
  }
  return ReadSpecies{.folder = std::move(*folder), .bones = *bones};
}

// The folders of `ids` read on a few threads: hundreds of models take the start a second in one.
std::vector<std::optional<core::Result<ReadSpecies>>> readAll(const assets::FileSystem& files,
                                                              const std::filesystem::path& folder,
                                                              std::span<const std::string> ids,
                                                              const SpeciesFolderLimits& limits) {
  std::vector<std::optional<core::Result<ReadSpecies>>> read(ids.size());
  std::atomic<std::size_t> next{0};
  const auto work = [&] {
    for (std::size_t at = next++; at < ids.size(); at = next++) {
      read[at] = readSpecies(files, folder / ids[at], limits);
    }
  };
  const std::size_t threads =
      std::min<std::size_t>({ids.size(), std::max(1U, std::thread::hardware_concurrency()), 8});
  std::vector<std::jthread> helpers;
  for (std::size_t helper = 1; helper < threads; ++helper) {
    helpers.emplace_back(work);
  }
  work();
  helpers.clear();
  return read;
}

} // namespace

SpeciesPacks::SpeciesPacks(std::filesystem::path folder, const SpeciesFolderLimits& limits)
    : SpeciesPacks(std::array{SpeciesSource{.folder = std::move(folder)}}, limits) {}

SpeciesPacks::SpeciesPacks(std::span<const SpeciesSource> sources,
                           const SpeciesFolderLimits& limits) {
  for (const SpeciesSource& source : sources) {
    readSource(source, limits);
  }
  dropMissingDependencies();
  addPacks();
}

void SpeciesPacks::readSource(const SpeciesSource& source, const SpeciesFolderLimits& limits) {
  auto ids = readLoadOrder(source.folder);
  if (!ids) {
    leftOut_.push_back({.folder = source.folder.string(), .reason = ids.error().message});
    return;
  }
  std::set<std::string, std::less<>> seen;
  std::vector<std::string> admitted;
  for (const std::string& id : *ids) {
    auto parsed = SpeciesId::parse(id);
    const auto earlier = std::ranges::find(
        species_, id, [](const SpeciesFolder& folder) { return folder.id().str(); });
    if (!parsed || parsed->isOriginal() || !seen.insert(id).second || earlier != species_.end()) {
      leftOut_.push_back(
          {.folder = id,
           .reason = !parsed                ? parsed.error().message
                     : parsed->isOriginal() ? "an installed species is author.name"
                     : earlier == species_.end()
                         ? "listed twice"
                         : std::format("already loaded from {}", earlier->root().string())});
      continue;
    }
    admitted.push_back(id);
  }
  auto read = readAll(disk_, source.folder, admitted, limits);
  for (std::size_t at = 0; at < admitted.size(); ++at) {
    auto& species = *read[at];
    if (!species) {
      leftOut_.push_back({.folder = admitted[at], .reason = species.error().message});
      continue;
    }
    species_.push_back(std::move(species->folder));
    boneCounts_.push_back(species->bones);
    carriers_.push_back(source.pack);
  }
}

void SpeciesPacks::dropMissingDependencies() {
  for (std::size_t i = 0; i < species_.size();) {
    const SpeciesId* missing = missingDependency(species_[i], species_);
    if (missing == nullptr) {
      ++i;
      continue;
    }
    leftOut_.push_back({.folder = species_[i].id().str(),
                        .reason = std::format("needs {}, which is not installed", missing->str())});
    species_.erase(species_.begin() + static_cast<std::ptrdiff_t>(i));
    boneCounts_.erase(boneCounts_.begin() + static_cast<std::ptrdiff_t>(i));
    carriers_.erase(carriers_.begin() + static_cast<std::ptrdiff_t>(i));
    i = 0;
  }
}

void SpeciesPacks::addPacks() {
  std::vector<std::string> authors;
  for (const SpeciesFolder& species : species_) {
    if (!std::ranges::contains(authors, species.id().author())) {
      authors.emplace_back(species.id().author());
    }
  }
  for (const std::string& author : authors) {
    std::vector<const SpeciesFolder*> own;
    for (const SpeciesFolder& species : species_) {
      if (species.id().author() == author) {
        own.push_back(&species);
      }
    }
    addPack(author, own);
  }
}

void SpeciesPacks::addPack(std::string_view author, std::span<const SpeciesFolder* const> species) {
  std::vector<std::int32_t> bones;
  std::vector<std::string> carriers;
  for (const SpeciesFolder* folder : species) {
    const auto at = static_cast<std::size_t>(folder - species_.data());
    bones.push_back(boneCounts_.at(at));
    if (!carriers_.at(at).empty() && !std::ranges::contains(carriers, carriers_.at(at))) {
      carriers.push_back(carriers_.at(at));
    }
  }
  auto tables =
      packTables(author, static_cast<std::int32_t>(packRoots_.size()), species, bones, carriers);
  if (!tables) {
    leftOut_.push_back({.folder = std::string{author}, .reason = tables.error().message});
    return;
  }
  const std::filesystem::path root = species.front()->root().parent_path() / author;
  for (const auto& [path, text] : *tables) {
    files_.addFile(root / path, text);
  }
  for (const SpeciesFolder* folder : species) {
    for (const std::string& file : folder->files()) {
      files_.linkFile(root / folder->id().assetFolder() / file, folder->root() / file);
    }
    if (const SpeciesSounds& sounds = folder->definition().sounds;
        sounds.like || !sounds.files.empty()) {
      files_.addFile(root / folder->id().assetFolder() / SpeciesSoundBankFile,
                     speciesSoundBank(folder->sounds().files, sounds.like));
    }
  }
  packRoots_.push_back(root);
  core::logInfo("species: pack {} with {} species", author, species.size());
}

} // namespace dwe::species
