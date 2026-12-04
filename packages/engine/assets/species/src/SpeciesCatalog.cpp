#include <SpeciesCatalog.hpp>
#include <dwe/core/yaml.hpp>

#include <algorithm>
#include <format>
#include <ranges>

#include "catalog/SpeciesFiles.hpp"
#include "folder/FolderYaml.hpp"

namespace dwe::species {

namespace {

std::string edgeName(const SpeciesEdge& edge) {
  return std::format("{} -> {}", edge.from, edge.to);
}

// The files of a species, read as text.
struct SpeciesTextFiles {
  std::optional<std::string> species;
  std::optional<std::string> edges;
  std::optional<std::string> chart;
};

core::Result<SpeciesTextFiles> readFiles(const assets::VirtualFileSystem& files,
                                         const SpeciesFileSet& set) {
  SpeciesTextFiles read;
  for (const auto& [leaf, into] :
       {std::pair{"species", &read.species}, {"evolution", &read.edges}, {"chart", &read.chart}}) {
    auto text = readSpeciesFile(files, set, leaf);
    if (!text) {
      return std::unexpected{text.error()};
    }
    *into = std::move(*text);
  }
  return read;
}

core::YamlNode yamlOr(const std::optional<std::string>& text) {
  if (!text) {
    return core::YamlNode::mapping();
  }
  auto parsed = core::parseYaml(*text);
  return parsed && parsed->isMapping() ? *parsed : core::YamlNode::mapping();
}

// The rows a disc species keeps in its folder, with its names by language.
core::Result<std::optional<OriginalSpecies>> originalOf(const assets::VirtualFileSystem& files,
                                                        const SpeciesFileSet& set,
                                                        const SpeciesTextFiles& read) {
  if (!set.id.isOriginal()) {
    return std::nullopt;
  }
  OriginalSpecies original{.id = set.id.str(),
                           .species = yamlOr(read.species),
                           .evolution = yamlOr(read.edges),
                           .chart = yamlOr(read.chart)};
  const auto index = originalIndexOf(original.species);
  if (!index) {
    return core::fail(std::format("{}: a disc species needs original.index", set.id.str()));
  }
  original.index = *index;
  for (const auto& [language, asset] : set.texts) {
    auto bytes = files.read(asset);
    auto text = bytes.and_then([&](const std::vector<std::byte>& raw) {
      return parseTextYaml({reinterpret_cast<const char*>(raw.data()), raw.size()}, asset.str());
    });
    if (!text) {
      return std::unexpected{text.error()};
    }
    original.names.emplace(language, std::move(text->name));
  }
  return original;
}

// One species of the catalog, or why it is left out.
core::Result<CatalogSpecies> readSpecies(const assets::VirtualFileSystem& files,
                                         const SpeciesFileSet& set,
                                         std::vector<SpeciesEdge>& edges) {
  auto read = readFiles(files, set);
  if (!read) {
    return std::unexpected{read.error()};
  }
  auto definition = parseSpeciesYaml(read->species.value_or(""), set.id.str());
  if (definition && definition->id != set.id) {
    return core::fail("its species.yaml names another species");
  }
  auto declared = definition.and_then([&](const SpeciesDefinition&) {
    return read->edges ? parseEdgesYaml(*read->edges, set.id, set.id.str())
                       : core::Result<std::vector<SpeciesEdge>>{};
  });
  auto hint = declared.and_then([&](const std::vector<SpeciesEdge>&) {
    return read->chart ? parseChartYaml(*read->chart, set.id.str()) : core::Result<ChartHint>{};
  });
  auto original = hint.and_then([&](const ChartHint&) { return originalOf(files, set, *read); });
  if (!original) {
    return std::unexpected{original.error()};
  }
  edges = std::move(*declared);
  return CatalogSpecies{.definition = std::move(*definition),
                        .chart = std::move(*hint),
                        .pack = files.packs()[set.pack].manifest.id,
                        .original = std::move(*original)};
}

} // namespace

core::Result<SpeciesCatalog> SpeciesCatalog::read(const assets::VirtualFileSystem& files) {
  SpeciesCatalog catalog;
  const std::vector<SpeciesFileSet> found = findSpeciesFiles(files);
  for (const SpeciesFileSet& set : found) {
    std::vector<SpeciesEdge> edges;
    auto species = readSpecies(files, set, edges);
    if (!species) {
      catalog.notes_.push_back({.kind = CatalogNoteKind::Disabled,
                                .what = set.id.str(),
                                .why = species.error().message});
      continue;
    }
    catalog.addEdges(edges);
    catalog.add(std::move(*species));
  }
  auto hash = hashSpeciesFiles(files, found);
  if (!hash) {
    return std::unexpected{hash.error()};
  }
  catalog.hash_ = std::move(*hash);
  return catalog;
}

void SpeciesCatalog::add(CatalogSpecies species) {
  const SpeciesHandle handle{static_cast<std::uint32_t>(species_.size())};
  handles_.insert_or_assign(species.definition.id.contentId(), handle);
  species_.push_back(std::move(species));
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
  const auto found = handles_.find(contentId);
  return found == handles_.end() ? std::nullopt : std::optional{found->second};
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
