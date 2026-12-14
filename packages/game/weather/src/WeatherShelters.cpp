#include "WeatherShelters.hpp"

#include <AssetsReadById.hpp>
#include <CoreYaml.hpp>
#include <WeatherClimate.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::weather {

namespace {

using assets::YamlReader;
using core::YamlNode;

ShelterRect readRect(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a sheltered rectangle", {"x", "y", "width", "height"})) {
    return {};
  }
  const ShelterRect rect{.x = reader.integer<std::int32_t>(reader.field(node, "x")),
                         .y = reader.integer<std::int32_t>(reader.field(node, "y")),
                         .width = reader.integer<std::int32_t>(reader.field(node, "width")),
                         .height = reader.integer<std::int32_t>(reader.field(node, "height"))};
  if (reader.ok() && (rect.width <= 0 || rect.height <= 0)) {
    reader.fail(node, "a sheltered rectangle is at least one pixel wide and high");
  }
  return rect;
}

WeatherShelter readShelter(YamlReader& reader, const YamlNode& node) {
  WeatherShelter shelter;
  if (!reader.expectKeys(node, "a shelter", {"maps", "rects"})) {
    return shelter;
  }
  for (const YamlNode& map : reader.sequence(reader.field(node, "maps"), "maps")) {
    std::string text = reader.text(map);
    if (reader.ok() && (text.empty() || text == "*")) {
      reader.fail(map, "a map pattern needs an id or a prefix before *");
    }
    shelter.maps.push_back(std::move(text));
  }
  for (const YamlNode& rect : reader.sequence(reader.field(node, "rects"), "rects")) {
    shelter.rects.push_back(readRect(reader, rect));
  }
  return shelter;
}

} // namespace

bool ShelterRect::contains(float px, float py) const {
  return px >= static_cast<float>(x) && py >= static_cast<float>(y) &&
         px < static_cast<float>(x + width) && py < static_cast<float>(y + height);
}

std::vector<ShelterRect> WeatherShelters::of(std::string_view mapId) const {
  std::vector<ShelterRect> rects;
  for (const WeatherShelter& shelter : shelters) {
    if (std::ranges::any_of(
            shelter.maps, [&](const std::string& pattern) { return mapMatches(pattern, mapId); })) {
      rects.insert(rects.end(), shelter.rects.begin(), shelter.rects.end());
    }
  }
  return rects;
}

core::Result<WeatherShelters> parseWeatherShelters(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("weather shelters: {}", tree.error().message)}};
  }
  YamlReader reader;
  WeatherShelters shelters;
  if (!reader.expectKeys(*tree, "the weather shelters", {"shelters"})) {
    return std::unexpected{reader.error("weather shelters")};
  }
  for (const YamlNode& node : reader.sequence(reader.field(*tree, "shelters"), "shelters")) {
    shelters.shelters.push_back(readShelter(reader, node));
  }
  return reader.finish(std::move(shelters), "weather shelters");
}

core::Result<WeatherShelters> loadWeatherShelters(const assets::VirtualFileSystem& files) {
  const auto text = assets::readDocumentText(files, "field/weather_shelters");
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseWeatherShelters(*text);
}

} // namespace dwe::game::weather
