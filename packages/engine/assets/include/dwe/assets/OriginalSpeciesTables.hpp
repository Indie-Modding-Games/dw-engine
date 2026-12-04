#pragma once

#include <dwe/core/error.hpp>
#include <dwe/core/yaml.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::assets {

// The format of a species folder that this engine reads (species.yaml `format`).
inline constexpr std::int32_t SpeciesFolderFormat = 1;

// The disc's per-species tables as dwx converts them (data/digimon, data/raise, data/evolution,
// data/evolution_chart) and the English names of its text, by the species' number.
struct OriginalTableDocuments {
  core::YamlNode digimon = core::YamlNode::mapping();
  std::optional<core::YamlNode> raise{};
  std::optional<core::YamlNode> evolution{};
  std::optional<core::YamlNode> chart{};
  std::vector<std::string> englishNames{};
};

// Files of species folders by their path in the pack (`digimon/agum/species.yaml`).
using FolderDocuments = std::map<std::string, core::YamlNode, std::less<>>;

// What dwx writes for the disc's species: one folder each (apps/docs/modding/species.md), with
// the rows of every table that belong to it, so no table keeps a row per species (D10).
core::Result<FolderDocuments> splitOriginalTables(const OriginalTableDocuments& tables);

// A disc species as its folder gives it back: its files and its names by language.
struct OriginalSpecies {
  std::string id{};
  std::int32_t index = 0;
  core::YamlNode species = core::YamlNode::mapping();
  core::YamlNode evolution = core::YamlNode::mapping();
  core::YamlNode chart = core::YamlNode::mapping();
  std::map<std::string, std::string, std::less<>> names{};
};

// The typed tables' documents made again from the disc species' folders, for the systems that
// read them (the view the catalog pack serves; the folders stay the only source). A table no
// species has rows of is an empty mapping.
struct OriginalTablesView {
  core::YamlNode digimon = core::YamlNode::mapping();
  core::YamlNode raise = core::YamlNode::mapping();
  core::YamlNode evolution = core::YamlNode::mapping();
  core::YamlNode chart = core::YamlNode::mapping();
  // `digimon_names.<id>` by language.
  std::map<std::string, core::YamlNode, std::less<>> names{};
};

// The number of a disc species, from its species.yaml (`original.index`); nothing for a new one.
[[nodiscard]] std::optional<std::int32_t> originalIndexOf(const core::YamlNode& species);

// The view, with the rows in the order of the species' numbers.
core::Result<OriginalTablesView> joinOriginalTables(std::span<const OriginalSpecies> species);

} // namespace dwe::assets
