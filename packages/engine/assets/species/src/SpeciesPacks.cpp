#include <SpeciesPacks.hpp>
#include <dwe/core/log.hpp>

#include <algorithm>
#include <format>
#include <set>

#include "packs/LoadOrder.hpp"
#include "packs/PackTables.hpp"

namespace dwe::species {

namespace {

std::string keyOf(const std::filesystem::path& path) {
  return path.lexically_normal().generic_string();
}

std::string textOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::vector<std::byte> bytesOf(std::string_view text) {
  const auto* first = reinterpret_cast<const std::byte*>(text.data());
  return {first, first + text.size()};
}

} // namespace

SpeciesPacks::SpeciesPacks(std::filesystem::path folder, const SpeciesFolderLimits& limits)
    : folder_(std::move(folder)) {
  auto ids = readLoadOrder(folder_);
  if (!ids) {
    leftOut_.push_back({.folder = folder_.string(), .reason = ids.error().message});
    return;
  }
  readSpecies(*ids, limits);
  dropMissingDependencies();
  addPacks();
}

void SpeciesPacks::readSpecies(std::span<const std::string> ids,
                               const SpeciesFolderLimits& limits) {
  std::set<std::string, std::less<>> seen;
  for (const std::string& id : ids) {
    if (auto parsed = SpeciesId::parse(id); !parsed || !seen.insert(id).second) {
      leftOut_.push_back(
          {.folder = id, .reason = parsed ? "listed twice" : parsed.error().message});
      continue;
    }
    auto read = SpeciesFolder::read(disk_, folder_ / id, limits);
    auto bones = read.and_then([&](const SpeciesFolder&) {
      return disk_.readFile(folder_ / id / "contract.yaml").and_then([](const auto& bytes) {
        return contractBoneCount(textOf(bytes));
      });
    });
    if (!bones) {
      leftOut_.push_back({.folder = id, .reason = bones.error().message});
      continue;
    }
    species_.push_back(std::move(*read));
    boneCounts_.push_back(*bones);
  }
}

void SpeciesPacks::dropMissingDependencies() {
  for (bool dropped = true; dropped;) {
    dropped = false;
    for (std::size_t i = 0; i < species_.size(); ++i) {
      const auto missing =
          std::ranges::find_if(species_[i].definition().dependencies, [&](const SpeciesId& needed) {
            return std::ranges::none_of(
                species_, [&](const SpeciesFolder& other) { return other.id() == needed; });
          });
      if (missing == species_[i].definition().dependencies.end()) {
        continue;
      }
      leftOut_.push_back(
          {.folder = species_[i].id().str(),
           .reason = std::format("needs {}, which is not installed", missing->str())});
      species_.erase(species_.begin() + static_cast<std::ptrdiff_t>(i));
      boneCounts_.erase(boneCounts_.begin() + static_cast<std::ptrdiff_t>(i));
      dropped = true;
      break;
    }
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
  for (const SpeciesFolder* folder : species) {
    bones.push_back(boneCounts_.at(static_cast<std::size_t>(folder - species_.data())));
  }
  auto tables = packTables(author, static_cast<std::int32_t>(packRoots_.size()), species, bones);
  if (!tables) {
    leftOut_.push_back({.folder = std::string{author}, .reason = tables.error().message});
    return;
  }
  const std::filesystem::path root = folder_ / author;
  for (auto& [path, text] : *tables) {
    files_.insert_or_assign(keyOf(root / path), std::move(text));
  }
  for (const SpeciesFolder* folder : species) {
    for (const std::string& file : folder->files()) {
      files_.insert_or_assign(keyOf(root / folder->id().assetFolder() / file),
                              folder->root() / file);
    }
  }
  packRoots_.push_back(root);
  core::logInfo("species: pack {} with {} species", author, species.size());
}

core::Result<std::vector<std::string>>
SpeciesPacks::listFiles(const std::filesystem::path& folder) const {
  const std::string prefix = keyOf(folder) + "/";
  std::vector<std::string> listed;
  for (auto entry = files_.lower_bound(prefix);
       entry != files_.end() && entry->first.starts_with(prefix); ++entry) {
    listed.push_back(entry->first.substr(prefix.size()));
  }
  return listed;
}

core::Result<std::vector<std::byte>>
SpeciesPacks::readFile(const std::filesystem::path& file) const {
  const auto found = files_.find(keyOf(file));
  if (found == files_.end()) {
    return core::fail(std::format("{}: no such species file", file.generic_string()));
  }
  if (const auto* text = std::get_if<std::string>(&found->second)) {
    return bytesOf(*text);
  }
  return disk_.readFile(std::get<std::filesystem::path>(found->second));
}

core::Result<std::uint64_t> SpeciesPacks::fileSize(const std::filesystem::path& file) const {
  const auto found = files_.find(keyOf(file));
  if (found == files_.end()) {
    return core::fail(std::format("{}: no such species file", file.generic_string()));
  }
  if (const auto* text = std::get_if<std::string>(&found->second)) {
    return text->size();
  }
  return disk_.fileSize(std::get<std::filesystem::path>(found->second));
}

} // namespace dwe::species
