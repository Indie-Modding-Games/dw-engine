#include "MapGritReader.hpp"

#include <array>
#include <format>
#include <utility>

#include "MapLayersValues.hpp"

namespace dwe::assets::layers {

using core::YamlNode;

namespace {

constexpr std::string_view CrackKey = "from";
constexpr std::string_view GritFallsKey = "falls";
constexpr std::string_view WidthKey = "width";
constexpr std::string_view GritKindKey = "kind";
constexpr glm::vec2 FallsRange{8.0F, 400.0F};
constexpr glm::vec2 WidthRange{1.0F, 40.0F};
constexpr std::array GritKinds{std::pair{std::string_view{"sand"}, MapGritKind::Sand},
                               std::pair{std::string_view{"pebbles"}, MapGritKind::Pebbles}};

MapGrit readOneGrit(YamlReader& reader, const YamlNode& node) {
  MapGrit grit;
  if (!reader.expectKeys(node, "a grit", {CrackKey, GritFallsKey, GritKindKey}, {WidthKey})) {
    return grit;
  }
  grit.from = pair(reader, reader.field(node, CrackKey), CrackKey);
  grit.falls = numberIn(reader, node, GritFallsKey, 0.0F, FallsRange);
  grit.width = numberIn(reader, node, WidthKey, grit.width, WidthRange);
  grit.kind = named(reader, reader.field(node, GritKindKey), GritKinds);
  return grit;
}

} // namespace

std::vector<MapGrit> readGrit(YamlReader& reader, const YamlNode& list) {
  std::vector<MapGrit> grit;
  for (const YamlNode& node : reader.sequence(list, GritKey)) {
    grit.push_back(readOneGrit(reader, node));
  }
  if (reader.ok() && grit.size() > MaxMapGrit) {
    reader.fail(list, std::format("{} grit, more than {}", grit.size(), MaxMapGrit));
  }
  return grit;
}

} // namespace dwe::assets::layers
