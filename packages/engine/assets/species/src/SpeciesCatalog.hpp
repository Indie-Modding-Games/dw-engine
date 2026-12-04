#pragma once

#include <CatalogNote.hpp>
#include <SpeciesDefinition.hpp>
#include <SpeciesHandle.hpp>
#include <dwe/assets/OriginalSpeciesTables.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::species {

// A species the catalog has: its species.yaml, its chart hint and the pack that gives it.
struct CatalogSpecies {
  SpeciesDefinition definition;
  ChartHint chart{};
  std::string pack{};
  // A disc species' rows of the original's tables, as its folder keeps them; nothing for a new one.
  std::optional<assets::OriginalSpecies> original{};
};

// The edges whose two ends are installed, and a note for each one left out.
struct EdgeSelection {
  std::vector<SpeciesEdge> edges{};
  std::vector<CatalogNote> pruned{};
};

// Every species the mounted packs give, in load order: the disc's (digimon/<name>/species, from the
// engine's own packs) and the installed ones (digimon/<author>/<name>/species, SpeciesPacks), with
// the evolution edges they declare. Each (from, to) edge is kept once: when two species declare it,
// the one that loads later wins and the conflict is noted. Ids become handles here, once (D12).
class SpeciesCatalog {
public:
  static core::Result<SpeciesCatalog> read(const assets::VirtualFileSystem& files);

  [[nodiscard]] std::span<const CatalogSpecies> species() const { return species_; }
  // The handle of a species by its content id (`author:name`, `agum`).
  [[nodiscard]] std::optional<SpeciesHandle> find(std::string_view contentId) const;
  [[nodiscard]] const CatalogSpecies& at(SpeciesHandle handle) const;
  // Every declared edge, in load order.
  [[nodiscard]] std::span<const SpeciesEdge> edges() const { return edges_; }
  [[nodiscard]] std::span<const CatalogNote> notes() const { return notes_; }
  // A hash of every species' files, to compare two catalogs (a network greeting, a cache).
  // Computed from the files' bytes before they are parsed (hashSpeciesFiles).
  [[nodiscard]] const std::string& hash() const { return hash_; }
  // The edges whose ends `installed` knows, by content id.
  [[nodiscard]] EdgeSelection
  activeEdges(const std::function<bool(std::string_view)>& installed) const;

private:
  void addEdges(std::span<const SpeciesEdge> edges);
  void add(CatalogSpecies species);

  std::vector<CatalogSpecies> species_;
  std::map<std::string, SpeciesHandle, std::less<>> handles_;
  std::vector<SpeciesEdge> edges_;
  std::vector<CatalogNote> notes_;
  std::string hash_;
};

} // namespace dwe::species
