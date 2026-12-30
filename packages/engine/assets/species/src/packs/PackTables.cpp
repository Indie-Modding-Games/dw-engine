#include "packs/PackTables.hpp"

#include <AssetsLuaApi.hpp>
#include <CoreYaml.hpp>
#include <SpeciesEffects.hpp>

#include <format>
#include <set>

namespace dwe::species {

namespace {

using core::YamlNode;
using Style = YamlNode::ScalarStyle;

constexpr std::size_t MoveSlots = 16;
constexpr std::size_t SpecialSlots = 3;
constexpr std::string_view BaseVersion = "0.1.0";
constexpr std::string_view AnyVersion = "0.0.0";
constexpr std::string_view FinisherSuffix = "_finisher";
constexpr std::int32_t RangedRange = 2;
constexpr std::int32_t AreaRange = 3;
constexpr std::int32_t NeedsTargetFlag = 1;

YamlNode text(std::string_view value) {
  return YamlNode::scalar(std::string{value}, Style::Quoted);
}

YamlNode number(std::int32_t value) {
  return YamlNode::scalar(std::to_string(value));
}

YamlNode none() {
  return YamlNode::scalar("null");
}

YamlNode dependency(std::string_view id, std::string_view minVersion = BaseVersion) {
  YamlNode node = YamlNode::mapping();
  node.set("id", text(id));
  node.set("min_version", text(minVersion));
  return node;
}

YamlNode manifest(std::string_view author, std::int32_t priority, PackCarriers carriers) {
  YamlNode root = YamlNode::mapping();
  root.set("id", text(author));
  root.set("version", text("1.0.0"));
  root.set("layer", text("mods"));
  root.set("priority", number(priority));
  root.set("api", text(std::format("{}.{}", assets::SupportedLuaApi.major,
                                   assets::SupportedLuaApi.minor)));
  YamlNode name = YamlNode::mapping();
  name.set("en", text(std::format("Species by {}", author)));
  root.set("name", std::move(name));
  YamlNode dependencies = YamlNode::sequence();
  dependencies.append(dependency("base"));
  dependencies.append(dependency("game"));
  for (const std::string& carrier : carriers) {
    dependencies.append(dependency(carrier, AnyVersion));
  }
  root.set("dependencies", std::move(dependencies));
  YamlNode contracts = YamlNode::sequence();
  contracts.append(text("digimon/*/*/contract"));
  YamlNode schemas = YamlNode::mapping();
  schemas.set("model_contract", std::move(contracts));
  root.set("schemas", std::move(schemas));
  return root;
}

std::string finisherId(const SpeciesDefinition& species) {
  return std::format("{}{}", species.id.contentId(), FinisherSuffix);
}

YamlNode digimonRow(const SpeciesDefinition& species, std::int32_t bones,
                    std::string_view englishName) {
  YamlNode row = YamlNode::mapping();
  row.set("id", text(species.id.contentId()));
  row.set("name", text(englishName));
  row.set("file_name", none());
  row.set("bone_count", number(bones));
  row.set("radius", number(species.radius));
  row.set("height", number(species.height));
  row.set("type", number(species.type));
  row.set("level", number(species.level));
  YamlNode special = YamlNode::sequence();
  for (std::size_t slot = 0; slot < SpecialSlots; ++slot) {
    special.append(slot < species.specialties.size() ? number(species.specialties[slot]) : none());
  }
  row.set("special", std::move(special));
  row.set("drop_item", none());
  row.set("drop_chance", number(0));
  std::vector<std::string> known = species.moves;
  if (species.finisher) {
    known.push_back(finisherId(species));
  }
  YamlNode moves = YamlNode::sequence();
  for (std::size_t slot = 0; slot < MoveSlots; ++slot) {
    moves.append(slot < known.size() ? text(known[slot]) : none());
  }
  row.set("moves", std::move(moves));
  if (species.effects != assets::SpeciesEffects{}) {
    row.set("effects", assets::speciesEffectsNode(species.effects));
  }
  return row;
}

// The move a species' `finisher:` adds (assets::MoveEntry), named after its English text.
YamlNode finisherRow(const SpeciesDefinition& species, std::string_view englishName) {
  const SpeciesFinisher& finisher = *species.finisher;
  YamlNode row = YamlNode::mapping();
  row.set("id", text(finisherId(species)));
  row.set("name", text(englishName));
  for (const auto& [key, value] :
       {std::pair{"distance", finisher.distance},
        {"power", finisher.power},
        {"mp_cost", finisher.mpCost},
        {"iframes", finisher.iframes},
        {"range", finisher.area ? AreaRange : RangedRange},
        {"special", finisher.special.value_or(species.specialties.front())},
        {"status", finisher.status},
        {"accuracy", finisher.accuracy},
        {"status_chance", finisher.statusChance},
        {"unknown_0d", NeedsTargetFlag},
        {"unknown_0e", 0},
        {"unknown_0f", 0}}) {
    row.set(key, number(value));
  }
  row.set("finisher", YamlNode::scalar("true"));
  if (finisher.dodgeable) {
    row.set("dodgeable", YamlNode::scalar("true"));
  }
  if (finisher.effect) {
    row.set("effect", text(*finisher.effect));
  }
  return row;
}

std::string finisherName(const SpeciesFolder& folder, std::string_view language) {
  for (const SpeciesText* text : {&folder.text(language), &folder.text(SpeciesFallbackLanguage)}) {
    if (!text->finisher.empty()) {
      return text->finisher;
    }
  }
  return folder.text(SpeciesFallbackLanguage).name;
}

YamlNode raiseRow(const SpeciesDefinition& species) {
  const SpeciesCare& care = species.care;
  YamlNode row = YamlNode::mapping();
  row.set("digimon", text(species.id.contentId()));
  YamlNode hours = YamlNode::sequence();
  for (const std::int32_t hour : care.hungerHours) {
    hours.append(number(hour));
  }
  row.set("hunger_times", std::move(hours));
  for (const auto& [key, value] : {std::pair{"energy_cap", care.energyCap},
                                   {"energy_threshold", care.energyThreshold},
                                   {"energy_usage", care.energyUsage},
                                   {"poop_timer", care.poopTimer},
                                   {"unknown_0e", 0},
                                   {"poop_size", care.poopSize}}) {
    row.set(key, number(value));
  }
  row.set("favorite_food", text(care.favoriteFood));
  for (const auto& [key, value] : {std::pair{"sleep_cycle", care.sleepCycle},
                                   {"favored_region", care.favoredRegion},
                                   {"training_type", care.trainingType},
                                   {"default_weight", care.weight}}) {
    row.set(key, number(value));
  }
  YamlNode view = YamlNode::mapping();
  view.set("x", number(care.view[0]));
  view.set("y", number(care.view[1]));
  view.set("z", number(care.view[2]));
  row.set("view", std::move(view));
  if (care.free) {
    row.set("free", YamlNode::scalar("true"));
  }
  return row;
}

core::Result<void> emitInto(PackTexts& texts, std::string path, const YamlNode& node) {
  auto emitted = core::emitYaml(node);
  if (!emitted) {
    return std::unexpected{emitted.error()};
  }
  texts.insert_or_assign(std::move(path), std::move(*emitted));
  return {};
}

core::Result<void> addNames(PackTexts& texts, std::string_view author,
                            std::span<const SpeciesFolder* const> species) {
  std::set<std::string, std::less<>> languages;
  for (const SpeciesFolder* folder : species) {
    for (const auto& entry : folder->texts()) {
      languages.insert(entry.first);
    }
  }
  for (const std::string& language : languages) {
    YamlNode names = YamlNode::mapping();
    for (const SpeciesFolder* folder : species) {
      names.set(std::format("digimon_names.{}", folder->id().name()),
                text(folder->text(language).name));
      if (folder->definition().finisher) {
        names.set(std::format("move_names.{}{}", folder->id().name(), FinisherSuffix),
                  text(finisherName(*folder, language)));
      }
    }
    if (auto emitted = emitInto(texts, std::format("text/{}/{}.yaml", language, author), names);
        !emitted) {
      return emitted;
    }
  }
  return {};
}

} // namespace

core::Result<PackTexts> packTables(std::string_view author, std::int32_t priority,
                                   std::span<const SpeciesFolder* const> species,
                                   std::span<const std::int32_t> boneCounts,
                                   PackCarriers carriers) {
  PackTexts texts;
  YamlNode digimon = YamlNode::sequence();
  YamlNode raise = YamlNode::sequence();
  YamlNode finishers = YamlNode::sequence();
  for (std::size_t i = 0; i < species.size(); ++i) {
    const SpeciesDefinition& definition = species[i]->definition();
    if (definition.egg()) {
      continue;
    }
    digimon.append(
        digimonRow(definition, boneCounts[i], species[i]->text(SpeciesFallbackLanguage).name));
    raise.append(raiseRow(definition));
    if (definition.finisher) {
      finishers.append(finisherRow(definition, finisherName(*species[i], SpeciesFallbackLanguage)));
    }
  }
  if (!finishers.items().empty()) {
    YamlNode movesTable = YamlNode::mapping();
    movesTable.set("moves", std::move(finishers));
    if (auto emitted = emitInto(texts, "data/moves.yaml", movesTable); !emitted) {
      return std::unexpected{emitted.error()};
    }
  }
  YamlNode digimonTable = YamlNode::mapping();
  digimonTable.set("digimon", std::move(digimon));
  YamlNode raiseTable = YamlNode::mapping();
  raiseTable.set("raise", std::move(raise));
  for (const auto& [path, node] :
       {std::pair{std::string{"pack.yaml"}, manifest(author, priority, carriers)},
        {std::string{"data/digimon.yaml"}, std::move(digimonTable)},
        {std::string{"data/raise.yaml"}, std::move(raiseTable)}}) {
    if (auto emitted = emitInto(texts, path, node); !emitted) {
      return std::unexpected{emitted.error()};
    }
  }
  if (auto named = addNames(texts, author, species); !named) {
    return std::unexpected{named.error()};
  }
  return texts;
}

core::Result<std::int32_t> contractBoneCount(std::string_view contract) {
  auto root = core::parseYaml(contract);
  if (!root) {
    return std::unexpected{root.error()};
  }
  const core::YamlNode* parents = root->find("joint_parents");
  if (parents == nullptr || !parents->isSequence() || parents->items().empty()) {
    return core::fail("contract.yaml: no joint_parents");
  }
  return static_cast<std::int32_t>(parents->items().size());
}

} // namespace dwe::species
