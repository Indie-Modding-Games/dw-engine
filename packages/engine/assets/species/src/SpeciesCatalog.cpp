#include <AssetsSpeciesFiles.hpp>
#include <AssetsSpeciesTablesPack.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesEgg.hpp>

#include <algorithm>
#include <format>
#include <ranges>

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
                                         const assets::SpeciesFileSet& set) {
  SpeciesTextFiles read;
  for (const auto& [leaf, into] :
       {std::pair{"species", &read.species}, {"evolution", &read.edges}, {"chart", &read.chart}}) {
    auto text = assets::readSpeciesFile(files, set, leaf);
    if (!text) {
      return std::unexpected{text.error()};
    }
    *into = std::move(*text);
  }
  return read;
}

// One species of the catalog, or why it is left out.
core::Result<CatalogSpecies> readSpecies(const assets::VirtualFileSystem& files,
                                         const assets::SpeciesFileSet& set,
                                         std::vector<SpeciesEdge>& edges) {
  auto read = readFiles(files, set);
  auto id = SpeciesId::parse(set.folder);
  if (!read || !id) {
    return std::unexpected{!read ? read.error() : id.error()};
  }
  auto definition = parseSpeciesYaml(read->species.value_or(""), set.folder);
  if (definition && definition->id != *id) {
    return core::fail("its species.yaml names another species");
  }
  auto declared = definition.and_then([&](const SpeciesDefinition&) {
    return read->edges ? parseEdgesYaml(*read->edges, *id, set.folder)
                       : core::Result<std::vector<SpeciesEdge>>{};
  });
  auto hint = declared.and_then([&](const std::vector<SpeciesEdge>&) {
    return read->chart ? parseChartYaml(*read->chart, set.folder) : core::Result<ChartHint>{};
  });
  auto original = hint.and_then(
      [&](const ChartHint&) { return assets::readOriginalSpecies(files, std::span{&set, 1}); });
  if (!original) {
    return std::unexpected{original.error()};
  }
  std::optional<std::string> hatch;
  if (definition->egg()) {
    auto baby = hatchOf(*definition, *declared);
    if (!baby) {
      return std::unexpected{baby.error()};
    }
    hatch = std::move(*baby);
  } else {
    edges = std::move(*declared);
  }
  return CatalogSpecies{.definition = std::move(*definition),
                        .chart = std::move(*hint),
                        .pack = files.packs()[set.pack].manifest.id,
                        .original = original->empty() ? std::nullopt
                                                      : std::optional{std::move(original->front())},
                        .hatch = std::move(hatch)};
}

} // namespace

core::Result<SpeciesCatalog> SpeciesCatalog::read(const assets::VirtualFileSystem& files) {
  SpeciesCatalog catalog;
  const std::vector<assets::SpeciesFileSet> found = assets::findSpeciesFiles(files);
  for (const assets::SpeciesFileSet& set : found) {
    std::vector<SpeciesEdge> edges;
    auto species = readSpecies(files, set, edges);
    if (!species) {
      catalog.notes_.push_back(
          {.kind = CatalogNoteKind::Disabled, .what = set.folder, .why = species.error().message});
      continue;
    }
    catalog.addEdges(edges);
    catalog.add(std::move(*species));
  }
  auto hash = assets::hashSpeciesFiles(files, found);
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

std::map<std::string, SpeciesDefinition, std::less<>>
installedDefinitions(const assets::VirtualFileSystem& files) {
  std::map<std::string, SpeciesDefinition, std::less<>> definitions;
  for (const assets::SpeciesFileSet& set : assets::findSpeciesFiles(files)) {
    if (set.original) {
      continue;
    }
    const auto text = assets::readSpeciesFile(files, set, "species");
    if (!text || !*text) {
      continue;
    }
    auto definition = parseSpeciesYaml(**text, set.folder);
    if (!definition) {
      continue;
    }
    std::string folder = set.folder;
    std::ranges::replace(folder, '.', '/');
    definitions.insert_or_assign(std::move(folder), std::move(*definition));
  }
  return definitions;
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

EggSelection SpeciesCatalog::eggs(const std::function<bool(std::string_view)>& baby) const {
  EggSelection selection;
  for (std::uint32_t index = 0; index < species_.size(); ++index) {
    const CatalogSpecies& species = species_[index];
    const std::string id = species.definition.id.contentId();
    if (!species.hatch || find(id) != SpeciesHandle{index}) {
      continue;
    }
    if (!baby(*species.hatch)) {
      selection.leftOut.push_back(
          {.kind = CatalogNoteKind::Disabled,
           .what = id,
           .why = std::format("it hatches into {}, which is no installed baby", *species.hatch)});
      continue;
    }
    if (selection.eggs.size() == MaxEggs) {
      selection.leftOut.push_back(
          {.kind = CatalogNoteKind::Disabled,
           .what = id,
           .why = std::format("the egg box is full: it holds {} eggs", MaxEggs)});
      continue;
    }
    selection.eggs.push_back(&species);
  }
  return selection;
}

} // namespace dwe::species
