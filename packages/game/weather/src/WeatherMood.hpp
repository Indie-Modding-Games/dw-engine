#pragma once

#include <WeatherClimate.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::weather {

// The weather a species likes and the one it dislikes.
struct WeatherLikes {
  WeatherKind likes = WeatherKind::None;
  WeatherKind dislikes = WeatherKind::None;

  friend bool operator==(const WeatherLikes&, const WeatherLikes&) = default;
};

// Who likes which weather: by name (a specialty or a species id).
struct NamedLikes {
  std::string name;
  WeatherLikes likes;
};

// How the weather sways the partner's happiness: every `everyMinutes` game minutes outdoors,
// `liked` under the weather it likes and `disliked` under the one it dislikes. A species row wins
// over its first specialty's.
struct WeatherMoodRules {
  std::int32_t everyMinutes = 0;
  std::int32_t liked = 0;
  std::int32_t disliked = 0;
  std::vector<NamedLikes> specialties;
  std::vector<NamedLikes> species;

  // The likes of a species whose first specialty is `specialty`; none when no row names either.
  [[nodiscard]] std::optional<WeatherLikes> likesOf(std::string_view speciesId,
                                                    std::string_view specialty) const;
  // The happiness change one step under `kind` gives a partner with these likes.
  [[nodiscard]] std::int32_t changeUnder(const WeatherLikes& likes, WeatherKind kind) const;
};

} // namespace dwe::game::weather
