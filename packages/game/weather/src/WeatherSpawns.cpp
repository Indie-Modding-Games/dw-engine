#include <WeatherSpawns.hpp>

#include <cstddef>
#include <vector>

namespace dwe::game::weather {

namespace {

constexpr std::uint64_t ChanceRange = 100;

} // namespace

std::optional<std::string> weatherSpawn(const SpawnWeatherRow& row, std::uint64_t roll,
                                        const std::function<bool(std::string_view)>& eligible) {
  if (row.chance <= 0 || roll % ChanceRange >= static_cast<std::uint64_t>(row.chance)) {
    return std::nullopt;
  }
  std::vector<const SpawnCandidate*> found;
  std::uint64_t total = 0;
  for (const SpawnCandidate& candidate : row.species) {
    if (candidate.weight > 0 && eligible(candidate.species)) {
      found.push_back(&candidate);
      total += static_cast<std::uint64_t>(candidate.weight);
    }
  }
  if (total == 0) {
    return std::nullopt;
  }
  std::uint64_t pick = splitmix(roll) % total;
  for (const SpawnCandidate* candidate : found) {
    const auto weight = static_cast<std::uint64_t>(candidate->weight);
    if (pick < weight) {
      return candidate->species;
    }
    pick -= weight;
  }
  return std::nullopt;
}

} // namespace dwe::game::weather
