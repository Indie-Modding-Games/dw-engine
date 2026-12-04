#include <dwe/assets/content_id.hpp>
#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/yaml.hpp>

#include <format>

#include "folder/FolderYaml.hpp"

namespace dwe::species {

namespace {

using core::YamlNode;

// A stat the requirements leave out (the evolution table's -1).
constexpr std::int32_t NoRequirement = -1;

// A species another file names: an installed one by its species id (`author.name`), a base one by
// its content id (`species_a`). Both come back as the tables name them.
std::string referenceOf(assets::YamlReader& reader, const YamlNode& node) {
  const std::string text = reader.text(node);
  if (!reader.ok()) {
    return {};
  }
  if (text.find(SpeciesIdSeparator) != std::string::npos) {
    if (auto id = SpeciesId::parse(text)) {
      return id->contentId();
    }
  } else if (auto id = assets::ContentId::parse(text); id && !id->isNamespaced()) {
    return text;
  }
  reader.fail(node, std::format("'{}' is no species: author.name or a base id", text));
  return {};
}

std::optional<SpeciesStats> readStats(assets::YamlReader& reader, const YamlNode* node) {
  if (node == nullptr) {
    return std::nullopt;
  }
  reader.expectKeys(*node, "stats", {}, {"hp", "mp", "offense", "defense", "speed", "brains"});
  const auto stat = [&](std::string_view key) {
    return reader.optionalInteger<std::int32_t>(*node, key).value_or(NoRequirement);
  };
  return SpeciesStats{.hp = stat("hp"),
                      .mp = stat("mp"),
                      .offense = stat("offense"),
                      .defense = stat("defense"),
                      .speed = stat("speed"),
                      .brains = stat("brains")};
}

EdgeRequirements readRequirements(assets::YamlReader& reader, const YamlNode& node) {
  reader.expectKeys(
      node, "requires", {},
      {"stats", "care_mistakes", "weight", "discipline", "happiness", "battles", "techniques"});
  EdgeRequirements requirements{
      .stats = readStats(reader, node.find("stats")),
      .careMistakesMax = std::nullopt,
      .weight = reader.optionalInteger<std::int32_t>(node, "weight"),
      .discipline = reader.optionalInteger<std::int32_t>(node, "discipline"),
      .happiness = reader.optionalInteger<std::int32_t>(node, "happiness"),
      .battlesMin = std::nullopt,
      .battlesMax = std::nullopt,
      .techniques = reader.optionalInteger<std::int32_t>(node, "techniques")};
  if (const YamlNode* mistakes = node.find("care_mistakes");
      mistakes != nullptr && reader.expectKeys(*mistakes, "care_mistakes", {"max"})) {
    requirements.careMistakesMax = reader.optionalInteger<std::int32_t>(*mistakes, "max");
  }
  if (const YamlNode* battles = node.find("battles");
      battles != nullptr && reader.expectKeys(*battles, "battles", {}, {"min", "max"})) {
    requirements.battlesMin = reader.optionalInteger<std::int32_t>(*battles, "min");
    requirements.battlesMax = reader.optionalInteger<std::int32_t>(*battles, "max");
  }
  return requirements;
}

void readSide(assets::YamlReader& reader, const YamlNode& list, const SpeciesId& owner, bool into,
              std::vector<SpeciesEdge>& edges) {
  const std::string self = owner.contentId();
  for (const YamlNode& item : reader.sequence(list, into ? "from" : "to")) {
    if (!reader.expectKeys(item, "edge", {"species"}, {"requires", "priority"})) {
      return;
    }
    const std::string other = referenceOf(reader, reader.field(item, "species"));
    if (other == self) {
      reader.fail(item, "a species does not evolve into itself");
    }
    SpeciesEdge edge{.from = into ? other : self,
                     .to = into ? self : other,
                     .requirements = {},
                     .priority = reader.optionalInteger<std::int32_t>(item, "priority").value_or(0),
                     .declaredBy = owner};
    if (const YamlNode* requirements = item.find("requires")) {
      edge.requirements = readRequirements(reader, *requirements);
    }
    edges.push_back(std::move(edge));
  }
}

} // namespace

core::Result<std::vector<SpeciesEdge>> parseEdgesYaml(std::string_view text, const SpeciesId& owner,
                                                      std::string_view file) {
  return readFolderYaml<std::vector<SpeciesEdge>>(
      text, file,
      [&](assets::YamlReader& reader,
          const YamlNode& root) -> core::Result<std::vector<SpeciesEdge>> {
        std::vector<SpeciesEdge> edges;
        if (reader.expectKeys(root, "evolution", {}, {"from", "to", "requirement", "paths"})) {
          if (const YamlNode* from = root.find("from")) {
            readSide(reader, *from, owner, true, edges);
          }
          if (const YamlNode* to = root.find("to")) {
            readSide(reader, *to, owner, false, edges);
          }
        }
        return edges;
      });
}

core::Result<ChartHint> parseChartYaml(std::string_view text, std::string_view file) {
  return readFolderYaml<ChartHint>(
      text, file, [](assets::YamlReader& reader, const YamlNode& root) -> core::Result<ChartHint> {
        ChartHint hint;
        if (reader.expectKeys(root, "chart", {}, {"near", "cell"})) {
          if (const YamlNode* near = root.find("near")) {
            hint.near = referenceOf(reader, *near);
          }
        }
        return hint;
      });
}

} // namespace dwe::species
