#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <format>

#include "folder/FolderYaml.hpp"
#include "folder/SoundsYaml.hpp"

namespace dwe::species {

namespace {

using core::YamlNode;

constexpr std::int32_t LastLevel = 6;
constexpr std::int32_t LastDiscLevel = 5;
constexpr std::size_t MaxMoves = 16;

std::int32_t intOf(assets::YamlReader& reader, const YamlNode& node, std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(node, key));
}

std::int32_t optionalInt(assets::YamlReader& reader, const YamlNode& node, std::string_view key,
                         std::int32_t fallback) {
  return reader.optionalInteger<std::int32_t>(node, key).value_or(fallback);
}

SpeciesStats readSpeciesStats(assets::YamlReader& reader, const YamlNode& node) {
  reader.expectKeys(node, "stats", {}, {"hp", "mp", "offense", "defense", "speed", "brains"});
  return {.hp = optionalInt(reader, node, "hp", 0),
          .mp = optionalInt(reader, node, "mp", 0),
          .offense = optionalInt(reader, node, "offense", 0),
          .defense = optionalInt(reader, node, "defense", 0),
          .speed = optionalInt(reader, node, "speed", 0),
          .brains = optionalInt(reader, node, "brains", 0)};
}

void readHunger(assets::YamlReader& reader, const YamlNode& node, SpeciesCare& care) {
  const auto hours = reader.sequence(node, "hunger_hours");
  if (hours.size() > care.hungerHours.size()) {
    reader.fail(node, "at most 8 meal hours");
    return;
  }
  care.hungerHours.fill(-1);
  for (std::size_t i = 0; i < hours.size(); ++i) {
    care.hungerHours.at(i) = reader.integer<std::int32_t>(hours[i]);
  }
}

void readView(assets::YamlReader& reader, const YamlNode& node, SpeciesCare& care) {
  if (reader.expectKeys(node, "view", {"x", "y", "z"})) {
    care.view = {intOf(reader, node, "x"), intOf(reader, node, "y"), intOf(reader, node, "z")};
  }
}

SpeciesCare readCare(assets::YamlReader& reader, const YamlNode& node) {
  SpeciesCare care;
  reader.expectKeys(node, "care", {},
                    {"hunger_hours", "energy_cap", "energy_threshold", "energy_usage", "poop_timer",
                     "poop_size", "favorite_food", "sleep_cycle", "favored_region", "training_type",
                     "weight", "view", "unknown_0e", "free"});
  if (const YamlNode* hours = node.find("hunger_hours")) {
    readHunger(reader, *hours, care);
  }
  if (const YamlNode* view = node.find("view")) {
    readView(reader, *view, care);
  }
  if (const YamlNode* food = node.find("favorite_food")) {
    care.favoriteFood = reader.text(*food);
  }
  care.energyCap = optionalInt(reader, node, "energy_cap", care.energyCap);
  care.energyThreshold = optionalInt(reader, node, "energy_threshold", care.energyThreshold);
  care.energyUsage = optionalInt(reader, node, "energy_usage", care.energyUsage);
  care.poopTimer = optionalInt(reader, node, "poop_timer", care.poopTimer);
  care.poopSize = optionalInt(reader, node, "poop_size", care.poopSize);
  care.sleepCycle = optionalInt(reader, node, "sleep_cycle", care.sleepCycle);
  care.favoredRegion = optionalInt(reader, node, "favored_region", care.favoredRegion);
  care.trainingType = optionalInt(reader, node, "training_type", care.trainingType);
  care.weight = optionalInt(reader, node, "weight", care.weight);
  if (const YamlNode* free = node.find("free")) {
    care.free = reader.boolean(*free);
  }
  return care;
}

std::vector<std::string> readTexts(assets::YamlReader& reader, const YamlNode* node,
                                   std::string_view what) {
  std::vector<std::string> texts;
  if (node != nullptr) {
    for (const YamlNode& item : reader.sequence(*node, what)) {
      texts.push_back(reader.text(item));
    }
  }
  return texts;
}

std::vector<SpeciesId> readDependencies(assets::YamlReader& reader, const YamlNode& root) {
  std::vector<SpeciesId> dependencies;
  for (const std::string& text : readTexts(reader, root.find("requires"), "requires")) {
    if (auto id = SpeciesId::parse(text)) {
      dependencies.push_back(*id);
    } else {
      reader.fail(*root.find("requires"), id.error().message);
    }
  }
  return dependencies;
}

core::Result<SpeciesDefinition> readSpecies(assets::YamlReader& reader, const YamlNode& root,
                                            std::string_view file) {
  reader.expectKeys(root, "species", {"format", "id", "level"},
                    {"type", "size", "stats", "care", "moves", "requires", "chibi", "original",
                     "battle", "shell", "sounds", "specialties", "finisher"});
  if (intOf(reader, root, "format") != SpeciesFormat && reader.ok()) {
    reader.fail(*root.find("format"), std::format("this engine reads format {}", SpeciesFormat));
  }
  const std::string idText = reader.text(reader.field(root, "id"));
  if (!reader.ok()) {
    return std::unexpected{reader.error(file)};
  }
  auto id = SpeciesId::parse(idText);
  if (!id) {
    return core::fail(std::format("{}: {}", file, id.error().message));
  }
  SpeciesDefinition species{.id = *id};
  species.level = intOf(reader, root, "level");
  species.disc = root.find("original") != nullptr;
  const std::int32_t highest = species.disc ? LastDiscLevel : LastLevel;
  if (reader.ok() && (species.level < EggLevel || species.level > highest)) {
    reader.fail(*root.find("level"), std::format("the level goes from 0 (egg) to {}",
                                                 species.disc ? "5 (ultimate)" : "6 (mega)"));
  }
  if (const YamlNode* shell = root.find("shell"); shell != nullptr && reader.ok()) {
    species.shell = reader.integer<std::int32_t>(*shell);
    if (reader.ok() && !species.egg()) {
      reader.fail(*shell, "only an egg (level 0) has a shell");
    } else if (reader.ok() && (*species.shell < 0 || *species.shell >= EggShells)) {
      reader.fail(*shell, std::format("the shell goes from 0 to {}", EggShells - 1));
    }
  }
  species.type = optionalInt(reader, root, "type", 0);
  if (const YamlNode* size = root.find("size");
      size != nullptr && reader.expectKeys(*size, "size", {"radius", "height"})) {
    species.radius = intOf(reader, *size, "radius");
    species.height = intOf(reader, *size, "height");
  }
  if (const YamlNode* stats = root.find("stats")) {
    species.stats = readSpeciesStats(reader, *stats);
  }
  if (const YamlNode* care = root.find("care")) {
    species.care = readCare(reader, *care);
  }
  species.moves = readTexts(reader, root.find("moves"), "moves");
  readSpeciesBattle(reader, root, species);
  if (species.moves.size() + (species.finisher ? 1 : 0) > MaxMoves) {
    reader.fail(root, "at most 16 moves (the finisher is one) for now");
  }
  species.dependencies = readDependencies(reader, root);
  if (const YamlNode* chibi = root.find("chibi")) {
    species.chibi = reader.boolean(*chibi);
  }
  if (const YamlNode* sounds = root.find("sounds")) {
    species.sounds = readSpeciesSounds(reader, *sounds);
  }
  return species;
}

} // namespace

core::Result<core::YamlNode> parseFolderYaml(std::string_view text, std::string_view file) {
  auto root = core::parseYaml(text);
  if (!root) {
    return core::fail(std::format("{}: {}", file, root.error().message));
  }
  return root;
}

core::Result<SpeciesDefinition> parseSpeciesYaml(std::string_view text, std::string_view file) {
  return readFolderYaml<SpeciesDefinition>(text, file,
                                           [&](assets::YamlReader& reader, const YamlNode& root) {
                                             return readSpecies(reader, root, file);
                                           });
}

core::Result<SpeciesText> parseTextYaml(std::string_view text, std::string_view file) {
  return readFolderYaml<SpeciesText>(
      text, file,
      [](assets::YamlReader& reader, const YamlNode& root) -> core::Result<SpeciesText> {
        reader.expectKeys(root, "text", {"name"}, {"description", "finisher"});
        SpeciesText read{
            .name = reader.text(reader.field(root, "name")), .description = {}, .finisher = {}};
        if (const YamlNode* description = root.find("description")) {
          read.description = reader.text(*description);
        }
        if (const YamlNode* finisher = root.find("finisher")) {
          read.finisher = reader.text(*finisher);
        }
        if (reader.ok() && read.name.empty()) {
          reader.fail(root, "the name is empty");
        }
        return read;
      });
}

} // namespace dwe::species
