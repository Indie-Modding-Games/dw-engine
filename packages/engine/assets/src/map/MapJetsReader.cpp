#include "MapJetsReader.hpp"

#include "MapLayersValues.hpp"

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

constexpr std::string_view NozzleKey = "from";
constexpr std::string_view TopKey = "top";
constexpr std::string_view LandsKey = "lands";
constexpr std::string_view LipKey = "lip";
constexpr std::string_view FallsToKey = "falls_to";
constexpr std::string_view LavaKey = "lava";

// Radii, across and down.
glm::vec2 radii(YamlReader& reader, const YamlNode& node, std::string_view what) {
  const glm::vec2 value = pair(reader, node, what);
  if (reader.ok() && (value.x <= 0.0F || value.y <= 0.0F)) {
    reader.fail(node, std::string{what} + " are the radii of a ring, over 0");
  }
  return value;
}

MapJet readJet(YamlReader& reader, const YamlNode& node) {
  MapJet jet;
  if (!reader.expectKeys(node, "a jet", {NozzleKey, TopKey, LandsKey},
                         {LipKey, FallsToKey, LavaKey})) {
    return jet;
  }
  jet.from = pair(reader, reader.field(node, NozzleKey), NozzleKey);
  jet.top = reader.number(reader.field(node, TopKey));
  jet.lands = radii(reader, reader.field(node, LandsKey), LandsKey);
  jet.to = jet.from;
  if (const YamlNode* lava = optionalField(node, LavaKey)) {
    jet.lava = reader.boolean(*lava);
  }
  const YamlNode* lip = optionalField(node, LipKey);
  const YamlNode* to = optionalField(node, FallsToKey);
  if ((lip == nullptr) != (to == nullptr)) {
    reader.fail(node, "a jet that goes over a lip needs falls_to, and only that one has it");
    return jet;
  }
  if (lip != nullptr) {
    jet.lip = radii(reader, *lip, LipKey);
    jet.to = pair(reader, *to, FallsToKey);
  }
  if (reader.ok() && jet.top >= jet.from.y) {
    reader.fail(node, "the top of a jet is above its nozzle");
  }
  if (reader.ok() && jet.to.y < jet.from.y) {
    reader.fail(node, "a jet falls to the height of its nozzle or lower");
  }
  return jet;
}

} // namespace

std::vector<MapJet> readJets(YamlReader& reader, const YamlNode& list) {
  std::vector<MapJet> jets;
  for (const YamlNode& node : reader.sequence(list, JetsKey)) {
    jets.push_back(readJet(reader, node));
  }
  return jets;
}

} // namespace dwe::assets::layers
