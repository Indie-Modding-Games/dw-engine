#include <AssetId.hpp>
#include <AssetsAmbience.hpp>
#include <CoreYaml.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <expected>
#include <format>
#include <iterator>
#include <span>
#include <utility>

#include "ambience/AmbienceYaml.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view Context = "ambience";

AmbienceSound readSound(YamlReader& reader, const YamlNode& node) {
  AmbienceSound sound;
  if (!reader.expectKeys(node, "a sound", {}, {"file", "animal", "gain", "wind", "shore_waves"})) {
    return sound;
  }
  sound.file = textOr(reader, node, "file");
  sound.animal = textOr(reader, node, "animal");
  if (sound.file.empty() == sound.animal.empty()) {
    reader.fail(node, "a sound has either a file or an animal");
  }
  sound.gain = gainOr(reader, node, "gain", 1.0F);
  sound.wind = positiveOr(reader, node, "wind", 1.0F);
  if (const YamlNode* waves = node.find("shore_waves")) {
    sound.shoreWaves = reader.boolean(*waves);
  }
  return sound;
}

AmbienceWave readWave(YamlReader& reader, const YamlNode& node) {
  AmbienceWave wave;
  if (!reader.expectKeys(node, "a wave", {"from", "calls", "to_sand"}, {"gain"})) {
    return wave;
  }
  wave.from = gainOr(reader, node, "from", 0.0F);
  wave.calls = textsOf(reader, node, "calls");
  if (wave.calls.empty()) {
    reader.fail(node, "a wave has one call at least");
  }
  wave.toSand = positiveOr(reader, node, "to_sand", 1.0F);
  wave.gain = gainOr(reader, node, "gain", 1.0F);
  return wave;
}

void readWaves(YamlReader& reader, const YamlNode& list, std::vector<AmbienceWave>& waves) {
  waves.clear();
  for (const YamlNode& wave : reader.sequence(list, "waves")) {
    waves.push_back(readWave(reader, wave));
  }
  if (reader.ok() && !std::ranges::is_sorted(waves, {}, &AmbienceWave::from)) {
    reader.fail(list, "the waves go from the smallest to the greatest");
  }
}

AmbienceBed readBed(YamlReader& reader, const YamlNode& node) {
  AmbienceBed bed;
  if (!reader.expectKeys(node, "a bed", {"day"},
                         {"dusk", "night", "rain", "animals", "rain_animals"})) {
    return bed;
  }
  const std::string day = reader.text(reader.field(node, "day"));
  const std::string dusk = textOr(reader, node, "dusk");
  const std::string night = textOr(reader, node, "night");
  bed.hours = {day, dusk.empty() ? day : dusk, night.empty() ? day : night};
  bed.rain = textOr(reader, node, "rain");
  bed.animals = textsOf(reader, node, "animals");
  bed.rainAnimals = textsOf(reader, node, "rain_animals");
  return bed;
}

AmbienceAnimal readAnimal(YamlReader& reader, const YamlNode& node) {
  AmbienceAnimal animal;
  if (!reader.expectKeys(node, "an animal", {"calls", "hours"}, {"gain", "weather"})) {
    return animal;
  }
  animal.calls = textsOf(reader, node, "calls");
  if (animal.calls.empty()) {
    reader.fail(node, "an animal has one call at least");
  }
  animal.hours = hoursOf(reader, reader.field(node, "hours"));
  animal.gain = gainOr(reader, node, "gain", 1.0F);
  const std::string weather = textOr(reader, node, "weather");
  if (weather == "wet") {
    animal.weather = AnimalWeather::Wet;
  } else if (!weather.empty() && weather != "fair") {
    reader.fail(node, std::format("the weather is fair or wet, not '{}'", weather));
  }
  return animal;
}

AmbienceRegion readRegion(YamlReader& reader, const YamlNode& node) {
  AmbienceRegion region;
  if (!reader.expectKeys(node, "a region", {"maps", "bed"}, {"animals"})) {
    return region;
  }
  region.maps = textsOf(reader, node, "maps");
  region.bed = reader.text(reader.field(node, "bed"));
  if (node.find("animals") != nullptr) {
    region.animals = textsOf(reader, node, "animals");
  }
  return region;
}

void readSilence(YamlReader& reader, const YamlNode& mix, std::string_view key,
                 std::array<float, 2>& silence) {
  const YamlNode* node = mix.find(key);
  if (node == nullptr) {
    return;
  }
  const auto pair = reader.sequence(*node, key, 2);
  if (pair.size() != 2) {
    return;
  }
  silence = {reader.number(pair[0]), reader.number(pair[1])};
  if (reader.ok() && !(silence[0] > 0.0F && silence[1] >= silence[0])) {
    reader.fail(*node, "a silence is the shortest and the longest, in seconds");
  }
}

void readMix(YamlReader& reader, const YamlNode& node, AmbienceMix& mix) {
  if (!reader.expectKeys(node, "the mix", {},
                         {"map_fade", "hour_fade", "scene_fade", "dialogue", "battle", "sources",
                          "side", "side_reach", "wave_reach", "call_silence", "place_silence"})) {
    return;
  }
  mix.mapFade = positiveOr(reader, node, "map_fade", mix.mapFade);
  mix.hourFade = positiveOr(reader, node, "hour_fade", mix.hourFade);
  mix.sceneFade = positiveOr(reader, node, "scene_fade", mix.sceneFade);
  mix.dialogue = gainOr(reader, node, "dialogue", mix.dialogue);
  mix.battle = gainOr(reader, node, "battle", mix.battle);
  mix.side = gainOr(reader, node, "side", mix.side);
  mix.sideReach = positiveOr(reader, node, "side_reach", mix.sideReach);
  mix.waveReach = positiveOr(reader, node, "wave_reach", mix.waveReach);
  if (const YamlNode* sources = node.find("sources")) {
    mix.sources = reader.integer<std::int32_t>(*sources);
    if (reader.ok() && (mix.sources < 0 || mix.sources > 8)) {
      reader.fail(*sources, "the sources heard at once are 0 to 8");
    }
  }
  readSilence(reader, node, "call_silence", mix.callSilence);
  readSilence(reader, node, "place_silence", mix.placeSilence);
}

template <typename T, typename Read>
void readNamed(YamlReader& reader, const YamlNode& root, std::string_view key,
               std::map<std::string, T, std::less<>>& into, const Read& read) {
  const YamlNode* node = root.find(key);
  if (node == nullptr) {
    return;
  }
  if (!node->isMapping()) {
    reader.fail(*node, std::format("{} is a mapping of names", key));
    return;
  }
  for (const auto& [name, entry] : node->entries()) {
    into.insert_or_assign(name, read(reader, entry));
  }
}

std::string aliasTarget(YamlReader& reader, const YamlNode& node) {
  return reader.text(node);
}

template <typename T>
const T* namedIn(const std::map<std::string, T, std::less<>>& all, const AmbienceNames& aliases,
                 std::string_view name) {
  const auto own = all.find(name);
  if (own != all.end()) {
    return &own->second;
  }
  const auto alias = aliases.find(name);
  if (alias == aliases.end()) {
    return nullptr;
  }
  const auto other = all.find(alias->second);
  return other != all.end() ? &other->second : nullptr;
}

} // namespace

std::optional<AmbienceHour> ambienceHourNamed(std::string_view name) {
  constexpr std::array<std::string_view, AmbienceHourCount> Names{"day", "dusk", "night"};
  const auto* const found = std::ranges::find(Names, name);
  return found != Names.end() ? std::optional{static_cast<AmbienceHour>(found - Names.begin())}
                              : std::nullopt;
}

const AmbienceSound* AmbienceCatalog::sound(std::string_view name) const {
  return namedIn(sounds, aliases, name);
}

const AmbienceBed* AmbienceCatalog::bed(std::string_view name) const {
  const auto found = beds.find(name);
  return found != beds.end() ? &found->second : nullptr;
}

const AmbienceAnimal* AmbienceCatalog::animal(std::string_view name) const {
  return namedIn(animals, aliases, name);
}

core::Result<void> addAmbience(AmbienceCatalog& catalog, std::string_view yaml) {
  auto document =
      readYamlDocument(yaml, Context, Context, {},
                       {"mix", "sounds", "aliases", "beds", "animals", "waves", "regions"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  if (const YamlNode* mix = root.find("mix")) {
    readMix(reader, *mix, catalog.mix);
  }
  readNamed(reader, root, "sounds", catalog.sounds, readSound);
  readNamed(reader, root, "aliases", catalog.aliases, aliasTarget);
  readNamed(reader, root, "beds", catalog.beds, readBed);
  readNamed(reader, root, "animals", catalog.animals, readAnimal);
  if (const YamlNode* waves = root.find("waves")) {
    readWaves(reader, *waves, catalog.waves);
  }
  std::vector<AmbienceRegion> regions;
  if (const YamlNode* list = root.find("regions")) {
    for (const YamlNode& region : reader.sequence(*list, "regions")) {
      regions.push_back(readRegion(reader, region));
    }
  }
  if (!reader.ok()) {
    return std::unexpected{reader.error(Context)};
  }
  catalog.regions.insert(catalog.regions.begin(), std::make_move_iterator(regions.begin()),
                         std::make_move_iterator(regions.end()));
  return {};
}

std::vector<std::string> catalogProblems(const AmbienceCatalog& catalog) {
  std::vector<std::string> problems;
  const auto animals = [&](const std::string& where, const std::vector<std::string>& names) {
    for (const std::string& name : names) {
      if (catalog.animal(name) == nullptr) {
        problems.push_back(std::format("{}: no animal is called '{}'", where, name));
      }
    }
  };
  for (const auto& [alias, target] : catalog.aliases) {
    if (!catalog.sounds.contains(target) && !catalog.animals.contains(target)) {
      problems.push_back(std::format("alias '{}': no sound is called '{}'", alias, target));
    }
  }
  for (const auto& [name, sound] : catalog.sounds) {
    if (!sound.animal.empty()) {
      animals(std::format("sound '{}'", name), {sound.animal});
    }
  }
  for (const auto& [name, bed] : catalog.beds) {
    const std::string where = std::format("bed '{}'", name);
    std::vector<std::string> loops{bed.hours.begin(), bed.hours.end()};
    if (!bed.rain.empty()) {
      loops.push_back(bed.rain);
    }
    std::ranges::sort(loops);
    const auto repeated = std::ranges::unique(loops);
    loops.erase(repeated.begin(), repeated.end());
    for (const std::string& loop : loops) {
      const AmbienceSound* sound = catalog.sound(loop);
      if (sound == nullptr || sound->file.empty()) {
        problems.push_back(std::format("{}: no sound with a file is called '{}'", where, loop));
      }
    }
    animals(where, bed.animals);
    animals(where, bed.rainAnimals);
  }
  for (const AmbienceRegion& region : catalog.regions) {
    const std::string where =
        std::format("region '{}'", region.maps.empty() ? std::string{} : region.maps.front());
    if (region.bed != NoBed && catalog.bed(region.bed) == nullptr) {
      problems.push_back(std::format("{}: no bed is called '{}'", where, region.bed));
    }
    animals(where, region.animals.value_or(std::vector<std::string>{}));
  }
  return problems;
}

core::Result<AmbienceCatalog> loadAmbienceCatalog(const VirtualFileSystem& files) {
  auto id = AssetId::parse(AmbienceId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  AmbienceCatalog catalog;
  for (const AssetSource& source : files.sources(*id)) {
    const auto bytes = files.read(source);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    const auto added = addAmbience(
        catalog, std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
    if (!added) {
      return std::unexpected{
          core::Error{std::format("pack {}: {}", source.packId, added.error().message)}};
    }
  }
  return catalog;
}

} // namespace dwe::assets
