#pragma once

#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The nature sound of the field's maps (an engine addition; apps/docs/modules/game/ambience.md):
// what there is to hear, as data of the packs. It only sounds: no rule, random number or save of
// the game reads it.
namespace dwe::assets {

class VirtualFileSystem;

enum class AmbienceHour : std::uint8_t { Day, Dusk, Night };
inline constexpr std::size_t AmbienceHourCount = 3;
using AmbienceHours = std::array<bool, AmbienceHourCount>;
inline constexpr AmbienceHours EveryHour{true, true, true};

[[nodiscard]] std::optional<AmbienceHour> ambienceHourNamed(std::string_view name);

// The bed of a map without one.
inline constexpr std::string_view NoBed = "none";

// A name maps may use: a loop's file, or an animal that calls from the place.
struct AmbienceSound {
  std::string file;
  std::string animal;
  float gain = 1.0F;
  // What its gain is multiplied by in full wind.
  float wind = 1.0F;
  // Waves on a shore: silent on a map that draws its own, which sound one by one.
  bool shoreWaves = false;
};

// The sound of a whole map: a sound for each hour, another in the rain (empty for the same), and
// the animals that call when the map names none.
struct AmbienceBed {
  std::array<std::string, AmbienceHourCount> hours;
  std::string rain;
  std::vector<std::string> animals;
  // Those that call in the rain wherever any animal may.
  std::vector<std::string> rainAnimals;
};

enum class AnimalWeather : std::uint8_t {
  Fair, // silent in the rain and the snow
  Wet,  // at any hour in the rain
};

struct AmbienceAnimal {
  std::vector<std::string> calls;
  AmbienceHours hours = EveryHour;
  AnimalWeather weather = AnimalWeather::Fair;
  float gain = 1.0F;
};

// The sounds of the waves a map draws, for those of a size.
struct AmbienceWave {
  // The least strength it is for: 1 is the greatest of a sea.
  float from = 0.0F;
  std::vector<std::string> calls;
  // Seconds from the start of its calls until the wave reaches the sand.
  float toSand = 0.0F;
  float gain = 1.0F;
};

// What the maps without a file of their own have; `maps` are ids, or prefixes that end in `*`.
struct AmbienceRegion {
  std::vector<std::string> maps;
  std::string bed;
  std::optional<std::vector<std::string>> animals;
};

struct AmbienceMix {
  // Seconds from one map, hour or scene to the next.
  float mapFade = 1.5F;
  float hourFade = 20.0F;
  float sceneFade = 0.6F;
  // What is left of the volume while someone speaks or a menu is open, and in a battle.
  float dialogue = 0.5F;
  float battle = 0.08F;
  // The sources heard at once.
  std::int32_t sources = 3;
  // How far to a side a source can be heard, 0 to 1, and the pixels at which it is halfway there.
  float side = 0.8F;
  float sideReach = 120.0F;
  // The pixels from which a wave the map draws is not heard.
  float waveReach = 450.0F;
  // The shortest and the longest silence between two calls of the animals, in seconds, and between
  // two of one that calls from a place.
  std::array<float, 2> callSilence{8.0F, 26.0F};
  std::array<float, 2> placeSilence{2.0F, 7.0F};
};

using AmbienceNames = std::map<std::string, std::string, std::less<>>;

// field/ambience.yaml: each pack's adds to those below it and replaces the names it repeats; the
// regions of the upper pack are looked at first.
struct AmbienceCatalog {
  std::map<std::string, AmbienceSound, std::less<>> sounds;
  AmbienceNames aliases;
  std::map<std::string, AmbienceBed, std::less<>> beds;
  std::map<std::string, AmbienceAnimal, std::less<>> animals;
  std::vector<AmbienceRegion> regions;
  // From the smallest to the greatest; a pack's list replaces the one below.
  std::vector<AmbienceWave> waves;
  AmbienceMix mix;

  // The sound a name or an alias stands for, or nullptr.
  [[nodiscard]] const AmbienceSound* sound(std::string_view name) const;
  [[nodiscard]] const AmbienceBed* bed(std::string_view name) const;
  // An animal, also by an alias.
  [[nodiscard]] const AmbienceAnimal* animal(std::string_view name) const;
};

// Adds a pack's document to the catalog.
core::Result<void> addAmbience(AmbienceCatalog& catalog, std::string_view yaml);

// Names that lead nowhere: a bed's, an alias's or a region's sound, bed or animal the catalog
// lacks.
[[nodiscard]] std::vector<std::string> catalogProblems(const AmbienceCatalog& catalog);

inline constexpr std::string_view AmbienceId = "field/ambience";

// Every pack's field/ambience, bottom to top; an empty catalog when no pack has one.
core::Result<AmbienceCatalog> loadAmbienceCatalog(const VirtualFileSystem& files);

} // namespace dwe::assets
