#include <WeatherEffectsYaml.hpp>
#include <WeatherMood.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::weather {

namespace {

constexpr std::string_view EveryMinutesKey = "every_minutes";
constexpr std::string_view LikedKey = "liked";
constexpr std::string_view DislikedKey = "disliked";
constexpr std::string_view SpecialtiesKey = "specialties";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view LikesKey = "likes";
constexpr std::string_view DislikesKey = "dislikes";

std::vector<NamedLikes> readLikes(assets::YamlReader& reader, const core::YamlNode& node) {
  std::vector<NamedLikes> rows;
  if (!node.isMapping()) {
    reader.fail(node, "likes must be a mapping of names to {likes, dislikes}");
    return rows;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    if (!reader.expectKeys(entry.value, "a row of likes", {LikesKey, DislikesKey}, {})) {
      continue;
    }
    NamedLikes row{.name = entry.key, .likes = {}};
    const core::YamlNode& likes = reader.field(entry.value, LikesKey);
    const core::YamlNode& dislikes = reader.field(entry.value, DislikesKey);
    row.likes.likes =
        effectKindNamed(reader, likes, reader.text(likes)).value_or(WeatherKind::None);
    row.likes.dislikes =
        effectKindNamed(reader, dislikes, reader.text(dislikes)).value_or(WeatherKind::None);
    rows.push_back(std::move(row));
  }
  return rows;
}

std::optional<WeatherLikes> named(const std::vector<NamedLikes>& rows, std::string_view name) {
  const auto found = std::ranges::find(rows, name, &NamedLikes::name);
  return found == rows.end() ? std::nullopt : std::optional{found->likes};
}

} // namespace

WeatherMoodRules readWeatherMood(assets::YamlReader& reader, const core::YamlNode& node) {
  WeatherMoodRules rules;
  if (!reader.expectKeys(node, "mood", {EveryMinutesKey, LikedKey, DislikedKey, SpecialtiesKey},
                         {SpeciesKey})) {
    return rules;
  }
  rules.everyMinutes = reader.integer<std::int32_t>(reader.field(node, EveryMinutesKey));
  rules.liked = reader.integer<std::int32_t>(reader.field(node, LikedKey));
  rules.disliked = reader.integer<std::int32_t>(reader.field(node, DislikedKey));
  rules.specialties = readLikes(reader, reader.field(node, SpecialtiesKey));
  if (const core::YamlNode* species = node.find(SpeciesKey)) {
    rules.species = readLikes(reader, *species);
  }
  return rules;
}

std::optional<WeatherLikes> WeatherMoodRules::likesOf(std::string_view speciesId,
                                                      std::string_view specialty) const {
  if (auto own = named(species, speciesId)) {
    return own;
  }
  return named(specialties, specialty);
}

std::int32_t WeatherMoodRules::changeUnder(const WeatherLikes& likes, WeatherKind kind) const {
  if (kind == WeatherKind::None) {
    return 0;
  }
  if (kind == likes.likes) {
    return liked;
  }
  return kind == likes.dislikes ? disliked : 0;
}

} // namespace dwe::game::weather
