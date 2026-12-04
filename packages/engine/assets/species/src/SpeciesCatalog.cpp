#include <SpeciesCatalog.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/sha1.hpp>

#include <algorithm>
#include <format>
#include <ranges>

#include "folder/FolderYaml.hpp"

namespace dwe::species {

namespace {

constexpr std::string_view SpeciesLeaf = "/species";

// A species file of the packs: the species it belongs to and the place of its pack.
struct FoundSpecies {
  SpeciesId id;
  std::size_t pack = 0;
};

std::optional<SpeciesId> speciesOfAsset(std::string_view asset) {
  const std::string prefix = std::format("{}/", assets::SpeciesFolder);
  if (!asset.starts_with(prefix) || !asset.ends_with(SpeciesLeaf)) {
    return std::nullopt;
  }
  const std::string_view folder =
      asset.substr(prefix.size(), asset.size() - prefix.size() - SpeciesLeaf.size());
  const std::size_t slash = folder.find('/');
  if (slash == std::string_view::npos || folder.find('/', slash + 1) != std::string_view::npos) {
    return std::nullopt;
  }
  auto id = SpeciesId::parse(
      std::format("{}{}{}", folder.substr(0, slash), SpeciesIdSeparator, folder.substr(slash + 1)));
  return id ? std::optional{*id} : std::nullopt;
}

std::vector<FoundSpecies> findSpecies(const assets::VirtualFileSystem& files) {
  std::vector<FoundSpecies> found;
  for (const assets::AssetId& asset : files.ids()) {
    const auto id = speciesOfAsset(asset.str());
    const auto sources = files.sources(asset);
    if (!id || sources.empty()) {
      continue;
    }
    const assets::MountedPack& pack = files.packOf(sources.back());
    const auto packs = files.packs();
    found.push_back({.id = *id, .pack = static_cast<std::size_t>(&pack - packs.data())});
  }
  std::ranges::stable_sort(found, {}, &FoundSpecies::pack);
  return found;
}

core::Result<std::optional<std::string>> readOptional(const assets::VirtualFileSystem& files,
                                                      const SpeciesId& id, std::string_view leaf) {
  auto asset = assets::AssetId::parse(std::format("{}/{}", id.assetFolder(), leaf));
  if (!asset || files.resolve(*asset) == nullptr) {
    return std::nullopt;
  }
  return files.read(*asset).transform([](const std::vector<std::byte>& bytes) {
    return std::optional{std::string{reinterpret_cast<const char*>(bytes.data()), bytes.size()}};
  });
}

std::string edgeName(const SpeciesEdge& edge) {
  return std::format("{} -> {}", edge.from, edge.to);
}

} // namespace

core::Result<SpeciesCatalog> SpeciesCatalog::read(const assets::VirtualFileSystem& files) {
  SpeciesCatalog catalog;
  std::string hashed;
  for (const FoundSpecies& found : findSpecies(files)) {
    auto species = readOptional(files, found.id, "species");
    auto edges = readOptional(files, found.id, "evolution");
    auto chart = readOptional(files, found.id, "chart");
    for (const auto* read : {&species, &edges, &chart}) {
      if (!*read) {
        return std::unexpected{read->error()};
      }
    }
    auto definition = parseSpeciesYaml(species->value_or(""), found.id.str());
    if (!definition || definition->id != found.id) {
      catalog.notes_.push_back({.kind = CatalogNoteKind::Disabled,
                                .what = found.id.str(),
                                .why = definition ? "its species.yaml names another species"
                                                  : definition.error().message});
      continue;
    }
    auto declared = edges->has_value() ? parseEdgesYaml(**edges, found.id, found.id.str())
                                       : std::vector<SpeciesEdge>{};
    auto hint = chart->has_value() ? parseChartYaml(**chart, found.id.str()) : ChartHint{};
    if (!declared || !hint) {
      catalog.notes_.push_back(
          {.kind = CatalogNoteKind::Disabled,
           .what = found.id.str(),
           .why = !declared ? declared.error().message : hint.error().message});
      continue;
    }
    hashed += std::format("{}\n{}\n{}\n{}\n", found.id.str(), species->value_or(""),
                          edges->value_or(""), chart->value_or(""));
    catalog.addEdges(*declared);
    catalog.species_.push_back({.definition = std::move(*definition),
                                .chart = std::move(*hint),
                                .pack = files.packs()[found.pack].manifest.id});
  }
  catalog.hash_ = core::toHex(core::sha1(std::as_bytes(std::span{hashed})));
  return catalog;
}

void SpeciesCatalog::addEdges(std::span<const SpeciesEdge> edges) {
  for (const SpeciesEdge& edge : edges) {
    const auto same = std::ranges::find_if(edges_, [&](const SpeciesEdge& known) {
      return known.from == edge.from && known.to == edge.to;
    });
    if (same == edges_.end()) {
      edges_.push_back(edge);
      continue;
    }
    if (same->requirements != edge.requirements || same->priority != edge.priority) {
      notes_.push_back({.kind = CatalogNoteKind::Conflict,
                        .what = edgeName(edge),
                        .why = std::format("{} and {} declare it differently; {} loads later",
                                           same->declaredBy.str(), edge.declaredBy.str(),
                                           edge.declaredBy.str())});
    }
    *same = edge;
  }
}

std::optional<SpeciesHandle> SpeciesCatalog::find(std::string_view contentId) const {
  const auto found = std::ranges::find_if(species_, [&](const CatalogSpecies& species) {
    return species.definition.id.contentId() == contentId;
  });
  if (found == species_.end()) {
    return std::nullopt;
  }
  return SpeciesHandle{static_cast<std::uint32_t>(found - species_.begin())};
}

const CatalogSpecies& SpeciesCatalog::at(SpeciesHandle handle) const {
  return species_.at(handle.value);
}

EdgeSelection
SpeciesCatalog::activeEdges(const std::function<bool(std::string_view)>& installed) const {
  EdgeSelection selection;
  for (const SpeciesEdge& edge : edges_) {
    const bool fromThere = installed(edge.from);
    if (fromThere && installed(edge.to)) {
      selection.edges.push_back(edge);
      continue;
    }
    selection.pruned.push_back(
        {.kind = CatalogNoteKind::Pruned,
         .what = edgeName(edge),
         .why = std::format("{} is not installed", fromThere ? edge.to : edge.from)});
  }
  return selection;
}

} // namespace dwe::species
