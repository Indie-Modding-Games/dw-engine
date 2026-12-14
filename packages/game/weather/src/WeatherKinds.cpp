#include "WeatherKinds.hpp"

#include <AssetsReadById.hpp>
#include <CoreYaml.hpp>
#include <WeatherYaml.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <tuple>
#include <utility>

namespace dwe::game::weather {

namespace {

using assets::YamlReader;
using core::YamlNode;

std::array<float, 3> readColour(YamlReader& reader, const YamlNode& node) {
  std::array<float, 3> colour{};
  const auto channels = reader.sequence(node, "a colour", colour.size());
  for (std::size_t i = 0; i < channels.size() && i < colour.size(); ++i) {
    colour.at(i) = readUnit(reader, channels[i], "a colour's channel");
  }
  return colour;
}

WeatherLook readLook(YamlReader& reader, const YamlNode& node) {
  WeatherLook look;
  if (!reader.expectKeys(node, "a custom weather's look", {},
                         {"cloud_cover", "rain", "snow", "sunshine", "fog", "storm", "wind"})) {
    return look;
  }
  const std::array<std::pair<std::string_view, float WeatherLook::*>, 7> fields{{
      {"cloud_cover", &WeatherLook::cloudCover},
      {"rain", &WeatherLook::rain},
      {"snow", &WeatherLook::snow},
      {"sunshine", &WeatherLook::sunshine},
      {"fog", &WeatherLook::fog},
      {"storm", &WeatherLook::storm},
      {"wind", &WeatherLook::wind},
  }};
  for (const auto& [key, field] : fields) {
    if (const YamlNode* value = node.find(key)) {
      look.*field = readUnit(reader, *value, key);
    }
  }
  return look;
}

CustomVeil readVeil(YamlReader& reader, const YamlNode& node) {
  CustomVeil veil;
  if (!reader.expectKeys(node, "a custom weather's veil", {"colour", "alpha"}, {"blend"})) {
    return veil;
  }
  veil.colour = readColour(reader, reader.field(node, "colour"));
  veil.alpha = readUnit(reader, reader.field(node, "alpha"), "the veil's alpha");
  if (const YamlNode* blend = node.find("blend")) {
    const std::string mode = reader.text(*blend);
    veil.additive = mode == "additive";
    if (reader.ok() && mode != "additive" && mode != "alpha") {
      reader.fail(*blend, "a veil blends by alpha or additive");
    }
  }
  return veil;
}

CustomShape readShape(YamlReader& reader, const YamlNode& node) {
  const std::string name = reader.text(node);
  constexpr std::array<std::pair<std::string_view, CustomShape>, 4> Shapes{{
      {"dot", CustomShape::Dot},
      {"streak", CustomShape::Streak},
      {"leaf", CustomShape::Leaf},
      {"petal", CustomShape::Petal},
  }};
  const auto* found =
      std::ranges::find(Shapes, name, [](const auto& shape) { return shape.first; });
  if (found == Shapes.end()) {
    if (reader.ok()) {
      reader.fail(node, "a particle is a dot, a streak, a leaf or a petal");
    }
    return CustomShape::Dot;
  }
  return found->second;
}

float readPositive(YamlReader& reader, const YamlNode& node, std::string_view what, float most) {
  const float value = reader.number(node);
  if (reader.ok() && (value < 0.0F || value > most)) {
    reader.fail(node, std::format("{} is from 0 to {}", what, most));
  }
  return value;
}

CustomParticles readParticles(YamlReader& reader, const YamlNode& node) {
  CustomParticles particles;
  if (!reader.expectKeys(node, "a custom weather's particles", {"shape", "colour"},
                         {"alpha", "per_screen", "size", "fall", "drift", "sway"})) {
    return particles;
  }
  particles.shape = readShape(reader, reader.field(node, "shape"));
  particles.colour = readColour(reader, reader.field(node, "colour"));
  if (const YamlNode* alpha = node.find("alpha")) {
    particles.alpha = readUnit(reader, *alpha, "the particles' alpha");
  }
  constexpr float MostPerScreen = 400.0F;
  constexpr float MostSize = 32.0F;
  constexpr float MostSpeed = 600.0F;
  const std::array<std::tuple<std::string_view, float CustomParticles::*, float>, 5> fields{{
      {"per_screen", &CustomParticles::perScreen, MostPerScreen},
      {"size", &CustomParticles::size, MostSize},
      {"fall", &CustomParticles::fall, MostSpeed},
      {"drift", &CustomParticles::drift, MostSpeed},
      {"sway", &CustomParticles::sway, MostSpeed},
  }};
  for (const auto& [key, field, most] : fields) {
    if (const YamlNode* value = node.find(key)) {
      particles.*field = readPositive(reader, *value, key, most);
    }
  }
  return particles;
}

CustomWeatherKind readKind(YamlReader& reader, const YamlNode& node) {
  CustomWeatherKind kind;
  if (!reader.expectKeys(node, "a custom weather", {"id", "look"},
                         {"dresses", "maps", "veil", "particles", "sound"})) {
    return kind;
  }
  kind.id = reader.text(reader.field(node, "id"));
  if (reader.ok() && !customWeatherId(kind.id)) {
    reader.fail(reader.field(node, "id"),
                "a custom weather's id is lowercase letters, digits and _, not a base weather's");
  }
  kind.look = readLook(reader, reader.field(node, "look"));
  if (const YamlNode* dresses = node.find("dresses")) {
    kind.dresses = weatherKindNamed(reader.text(*dresses));
    if (reader.ok() && (!kind.dresses || *kind.dresses == WeatherKind::None)) {
      reader.fail(*dresses, "a custom weather dresses a base weather");
    }
  }
  if (const YamlNode* maps = node.find("maps")) {
    for (const YamlNode& map : reader.sequence(*maps, "maps")) {
      kind.maps.push_back(reader.text(map));
    }
  }
  if (reader.ok() && kind.dresses.has_value() == kind.maps.empty()) {
    reader.fail(node, "a custom weather dresses a base weather on some maps: give both or neither");
  }
  if (const YamlNode* veil = node.find("veil")) {
    kind.veil = readVeil(reader, *veil);
  }
  if (const YamlNode* particles = node.find("particles")) {
    kind.particles = readParticles(reader, *particles);
  }
  if (const YamlNode* sound = node.find("sound")) {
    kind.sound = reader.text(*sound);
  }
  return kind;
}

} // namespace

bool customWeatherId(std::string_view name) {
  return !name.empty() && !weatherKindNamed(name) && std::ranges::all_of(name, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

const CustomWeatherKind* WeatherKinds::named(std::string_view id) const {
  const auto found = std::ranges::find(kinds, id, &CustomWeatherKind::id);
  return found != kinds.end() ? &*found : nullptr;
}

const CustomWeatherKind* WeatherKinds::dressing(WeatherKind kind, std::string_view mapId) const {
  const auto found = std::ranges::find_if(kinds, [&](const CustomWeatherKind& custom) {
    return custom.dresses == kind && std::ranges::any_of(custom.maps, [&](const std::string& map) {
             return mapMatches(map, mapId);
           });
  });
  return found != kinds.end() ? &*found : nullptr;
}

WeatherLook customLook(const CustomWeatherKind& kind, float strength) {
  const float s = std::clamp(strength, 0.0F, 1.0F);
  WeatherLook look = kind.look;
  for (float* field : {&look.cloudCover, &look.rain, &look.snow, &look.sunshine, &look.fog,
                       &look.storm, &look.wind}) {
    *field *= s;
  }
  look.kind = kind.dresses.value_or(WeatherKind::None);
  return look;
}

core::Result<WeatherKinds> parseWeatherKinds(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("weather kinds: {}", tree.error().message)}};
  }
  YamlReader reader;
  WeatherKinds kinds;
  if (!reader.expectKeys(*tree, "the custom weathers", {"kinds"})) {
    return std::unexpected{reader.error("weather kinds")};
  }
  for (const YamlNode& node : reader.sequence(reader.field(*tree, "kinds"), "kinds")) {
    CustomWeatherKind kind = readKind(reader, node);
    if (reader.ok() && kinds.named(kind.id) != nullptr) {
      reader.fail(node, std::format("custom weather {} is listed twice", kind.id));
    }
    kinds.kinds.push_back(std::move(kind));
  }
  return reader.finish(std::move(kinds), "weather kinds");
}

core::Result<WeatherKinds> loadWeatherKinds(const assets::VirtualFileSystem& files) {
  const auto text = assets::readDocumentText(files, "field/weather_kinds");
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseWeatherKinds(*text);
}

} // namespace dwe::game::weather
