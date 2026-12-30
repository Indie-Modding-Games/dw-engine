#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <SpeciesDefinition.hpp>
#include <YamlReader.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace dwe::species {

// A file of a species folder as YAML, its errors prefixed with `file`.
core::Result<core::YamlNode> parseFolderYaml(std::string_view text, std::string_view file);

// Parses a file of a species folder and reads it with read(reader, root), which gives a
// core::Result<Value>; the reader's errors name the file.
template <typename Value, typename Read>
core::Result<Value> readFolderYaml(std::string_view text, std::string_view file, Read&& read) {
  auto root = parseFolderYaml(text, file);
  if (!root) {
    return std::unexpected{root.error()};
  }
  assets::YamlReader reader;
  core::Result<Value> value = read(reader, *root);
  if (!value) {
    return value;
  }
  return reader.finish(std::move(*value), file);
}

// The readers of each file of a species folder. `file` names the file in the errors.
core::Result<SpeciesDefinition> parseSpeciesYaml(std::string_view text, std::string_view file);
core::Result<SpeciesText> parseTextYaml(std::string_view text, std::string_view file);
// The edges into it (`from:`) and out of it (`to:`), with the owner as their other end.
core::Result<std::vector<SpeciesEdge>> parseEdgesYaml(std::string_view text, const SpeciesId& owner,
                                                      std::string_view file);
core::Result<ChartHint> parseChartYaml(std::string_view text, std::string_view file);

// species.yaml's `specialties` (or its `battle` block's), the block's `effects` and `finisher`,
// after its level.
void readSpeciesBattle(assets::YamlReader& reader, const core::YamlNode& root,
                       SpeciesDefinition& species);

} // namespace dwe::species
