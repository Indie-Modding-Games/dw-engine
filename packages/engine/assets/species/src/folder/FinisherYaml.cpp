#include <CoreYaml.hpp>
#include <SpeciesEffects.hpp>
#include <YamlReader.hpp>

#include <charconv>
#include <format>

#include "folder/FolderYaml.hpp"

namespace dwe::species {

namespace {

using core::YamlNode;

constexpr std::size_t MaxSpecialties = 3;
constexpr std::int32_t Hundred = 100;

// `power`: one number, or one per level (`{4: 180, 5: 260}`) so a line can share the block.
std::int32_t readPower(assets::YamlReader& reader, const YamlNode& node, std::int32_t level) {
  if (!node.isMapping()) {
    return reader.integer<std::int32_t>(node);
  }
  for (const core::YamlEntry& entry : node.entries()) {
    std::int32_t key = -1;
    const auto [end, problem] =
        std::from_chars(entry.key.data(), entry.key.data() + entry.key.size(), key);
    if (problem != std::errc{} || end != entry.key.data() + entry.key.size()) {
      reader.fail(node, std::format("power: `{}` is not a level", entry.key));
      return 0;
    }
    if (key == level) {
      return reader.integer<std::int32_t>(entry.value);
    }
  }
  reader.fail(node, std::format("power: no power for level {}", level));
  return 0;
}

bool optionalFlag(assets::YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode* flag = node.find(key);
  return flag != nullptr && reader.boolean(*flag);
}

std::int32_t percentOf(assets::YamlReader& reader, const YamlNode& node, std::string_view key,
                       std::int32_t fallback) {
  const std::int32_t value = reader.optionalInteger<std::int32_t>(node, key).value_or(fallback);
  if (reader.ok() && (value < 0 || value > Hundred)) {
    reader.fail(*node.find(key), std::format("{} goes from 0 to 100", key));
  }
  return value;
}

SpeciesFinisher readFinisher(assets::YamlReader& reader, const YamlNode& node, std::int32_t level) {
  SpeciesFinisher finisher;
  if (!reader.expectKeys(node, "finisher", {"power"},
                         {"effect", "special", "area", "dodgeable", "accuracy", "status",
                          "status_chance", "distance", "iframes", "mp_cost"})) {
    return finisher;
  }
  finisher.power = readPower(reader, reader.field(node, "power"), level);
  if (const YamlNode* effect = node.find("effect")) {
    finisher.effect = reader.text(*effect);
  }
  finisher.special = reader.optionalInteger<std::int32_t>(node, "special");
  finisher.area = optionalFlag(reader, node, "area");
  finisher.dodgeable = optionalFlag(reader, node, "dodgeable");
  finisher.accuracy = percentOf(reader, node, "accuracy", finisher.accuracy);
  finisher.statusChance = percentOf(reader, node, "status_chance", finisher.statusChance);
  finisher.status = reader.optionalInteger<std::int32_t>(node, "status").value_or(finisher.status);
  finisher.distance =
      reader.optionalInteger<std::int32_t>(node, "distance").value_or(finisher.distance);
  finisher.iframes =
      reader.optionalInteger<std::int32_t>(node, "iframes").value_or(finisher.iframes);
  finisher.mpCost = reader.optionalInteger<std::int32_t>(node, "mp_cost").value_or(finisher.mpCost);
  return finisher;
}

std::vector<std::int32_t> readSpecialties(assets::YamlReader& reader, const YamlNode& node) {
  std::vector<std::int32_t> specialties;
  for (const YamlNode& item : reader.sequence(node, "specialties")) {
    specialties.push_back(reader.integer<std::int32_t>(item));
    if (reader.ok() && specialties.back() < 0) {
      reader.fail(item, "a specialty is 0 or more");
    }
  }
  if (reader.ok() && (specialties.empty() || specialties.size() > MaxSpecialties)) {
    reader.fail(node, "one to three specialties");
  }
  return specialties;
}

// The specialties of the `battle` block, whose empty places are null.
std::vector<std::int32_t> readBattleSpecialties(assets::YamlReader& reader,
                                                const YamlNode& special) {
  std::vector<std::int32_t> specialties;
  for (const YamlNode& item : reader.sequence(special, "special")) {
    if (!assets::YamlReader::isNull(item)) {
      specialties.push_back(reader.integer<std::int32_t>(item));
    }
  }
  return specialties;
}

} // namespace

void readSpeciesBattle(assets::YamlReader& reader, const YamlNode& root,
                       SpeciesDefinition& species) {
  const YamlNode* battle = root.find("battle");
  if (const YamlNode* specialties = root.find("specialties")) {
    species.specialties = readSpecialties(reader, *specialties);
  } else if (battle != nullptr) {
    const YamlNode* special = battle->find("special");
    auto own =
        special != nullptr ? readBattleSpecialties(reader, *special) : std::vector<std::int32_t>{};
    if (!own.empty()) {
      species.specialties = std::move(own);
    }
  }
  if (const YamlNode* effects = battle != nullptr ? battle->find("effects") : nullptr) {
    species.effects = assets::readSpeciesEffects(reader, *effects);
  }
  if (const YamlNode* finisher = root.find("finisher"); finisher != nullptr && reader.ok()) {
    if (species.egg()) {
      reader.fail(*finisher, "an egg has no finisher");
      return;
    }
    species.finisher = readFinisher(reader, *finisher, species.level);
  }
}

} // namespace dwe::species
