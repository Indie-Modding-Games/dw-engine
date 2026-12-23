#include <RulesetMessages.hpp>
#include <SpeciesExtra.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <format>
#include <utility>
#include <variant>

namespace dwe::ruleset {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SpeciesKey = "species";
// The battle section's moves.slot_techniques (game/battle reads the rest of the section).
constexpr std::string_view BattleSection = "battle";
constexpr std::string_view ExtraSlotTechniquesKey = "slot_techniques";
constexpr std::string_view SlotKey = "slot";
constexpr std::string_view MoveKey = "move";
// Read by the tournaments (packages/game/tournament: parseExtraPrizes), in the format of
// tournament.yaml.
constexpr std::string_view ExtraPrizesKey = "extra_prizes";
constexpr std::string_view CheckHoursKey = "check_hours";
constexpr std::string_view LifetimeHoursKey = "lifetime_hours";
constexpr std::string_view TamerLevelChanceKey = "tamer_level_chance";
constexpr std::string_view MegaKey = "mega";
// all_species: the wake-up specials, in the format of evolution.yaml's specials.wake_up.
constexpr std::string_view WakeUpKey = "wake_up";
constexpr std::string_view TargetKey = "target";
constexpr std::string_view CopyKey = "copy";

constexpr std::string_view RequirementKey = "requirement";
constexpr std::string_view GateKey = "gate";
constexpr std::string_view EvolvesFromKey = "evolves_from";
constexpr std::string_view EvolvesToKey = "evolves_to";
constexpr std::string_view StatsGainsKey = "stats_gains";
constexpr std::string_view RaiseKey = "raise";
constexpr std::string_view ExtraMovesKey = "moves";
constexpr std::string_view PartnerTypeKey = "partner_type";
constexpr std::string_view PartnerMovesKey = "partner_moves";
constexpr std::string_view EffectTypeKey = "effect_type";
constexpr std::string_view ClipsKey = "clips";
constexpr std::string_view FieldScaleKey = "field_scale";
constexpr std::string_view ExtraLevelKey = "level";
constexpr std::string_view ExtraChartKey = "chart";
constexpr std::string_view TraitKey = "trait";

constexpr std::int32_t NoRequirement = -1;
// The flags of a requirement row (EvoRequirements.flags).
constexpr std::int32_t BattlesAreMaximumFlag = 0x01;
constexpr std::int32_t CareIsMaximumFlag = 0x10;

constexpr std::int32_t HoursPerDay = 24;
// The highest level of a species row (ultimate).
constexpr std::int32_t HighestExtraLevel = 5;

std::int32_t optionalValue(YamlReader& reader, const YamlNode& node, std::string_view key) {
  return reader.optionalInteger<std::int32_t>(node, key).value_or(NoRequirement);
}

bool flag(YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode* value = node.find(key);
  return value != nullptr && reader.boolean(*value);
}

std::vector<std::string> ids(YamlReader& reader, const YamlNode& node, std::string_view what) {
  std::vector<std::string> list;
  for (const YamlNode& item : reader.sequence(node, what)) {
    list.push_back(reader.text(item));
  }
  return list;
}

assets::EvolutionRequirementEntry readRequirement(YamlReader& reader, const YamlNode& node,
                                                  std::string_view species) {
  reader.expectKeys(node, RequirementKey, {},
                    {"from", "hp", "mp", "offense", "defense", "speed", "brains", "care",
                     "care_is_maximum", "weight", "discipline", "happiness", "battles",
                     "battles_are_maximum", "techs"});
  assets::EvolutionRequirementEntry row;
  row.target = std::string{species};
  if (const YamlNode* from = node.find("from")) {
    row.digimon = reader.text(*from);
  }
  row.hp = optionalValue(reader, node, "hp");
  row.mp = optionalValue(reader, node, "mp");
  row.offense = optionalValue(reader, node, "offense");
  row.defense = optionalValue(reader, node, "defense");
  row.speed = optionalValue(reader, node, "speed");
  row.brain = optionalValue(reader, node, "brains");
  row.care = optionalValue(reader, node, "care");
  row.weight = optionalValue(reader, node, "weight");
  row.discipline = optionalValue(reader, node, "discipline");
  row.happiness = optionalValue(reader, node, "happiness");
  row.battles = optionalValue(reader, node, "battles");
  row.techs = optionalValue(reader, node, "techs");
  row.flags = (flag(reader, node, "care_is_maximum") ? CareIsMaximumFlag : 0) |
              (flag(reader, node, "battles_are_maximum") ? BattlesAreMaximumFlag : 0);
  return row;
}

std::int32_t hourOf(YamlReader& reader, const YamlNode& node) {
  const auto hour = reader.integer<std::int32_t>(node);
  if (hour < 0 || hour >= HoursPerDay) {
    reader.fail(node, messages::formatMessage(messages::OutOfRange, "an hour", HoursPerDay - 1));
  }
  return hour;
}

SpeciesGate readGate(YamlReader& reader, const YamlNode& node) {
  reader.expectKeys(node, GateKey, {}, {"triggers", "hours", "cup"});
  SpeciesGate gate;
  if (const YamlNode* triggers = node.find("triggers")) {
    for (const YamlNode& item : reader.sequence(*triggers, "triggers")) {
      gate.triggers.push_back(reader.integer<std::int32_t>(item));
    }
  }
  if (const YamlNode* hours = node.find("hours")) {
    reader.expectKeys(*hours, "hours", {"from", "to"});
    gate.hours = HourRange{.from = hourOf(reader, reader.field(*hours, "from")),
                           .to = hourOf(reader, reader.field(*hours, "to"))};
  }
  if (const YamlNode* cup = node.find("cup")) {
    gate.cup = reader.integer<std::int32_t>(*cup);
  }
  return gate;
}

assets::EvolutionStatsGainEntry readStats(YamlReader& reader, const YamlNode& node,
                                          std::string_view species) {
  reader.expectKeys(node, StatsGainsKey, {"hp", "mp", "offense", "defense", "speed", "brains"});
  return {.target = std::string{species},
          .index = std::nullopt,
          .hp = reader.integer<std::int32_t>(reader.field(node, "hp")),
          .mp = reader.integer<std::int32_t>(reader.field(node, "mp")),
          .offense = reader.integer<std::int32_t>(reader.field(node, "offense")),
          .defense = reader.integer<std::int32_t>(reader.field(node, "defense")),
          .speed = reader.integer<std::int32_t>(reader.field(node, "speed")),
          .brains = reader.integer<std::int32_t>(reader.field(node, "brains")),
          .targetDigimon = std::string{species}};
}

RaisePatch readRaise(YamlReader& reader, const YamlNode& node) {
  reader.expectKeys(node, RaiseKey, {CopyKey},
                    {"favorite_food", "default_weight", "energy_cap", "energy_threshold",
                     "energy_usage", "hunger_times"});
  RaisePatch patch{.copy = reader.text(reader.field(node, CopyKey))};
  if (const YamlNode* food = node.find("favorite_food")) {
    patch.favoriteFood = reader.text(*food);
  }
  patch.defaultWeight = reader.optionalInteger<std::int32_t>(node, "default_weight");
  patch.energyCap = reader.optionalInteger<std::int32_t>(node, "energy_cap");
  patch.energyThreshold = reader.optionalInteger<std::int32_t>(node, "energy_threshold");
  patch.energyUsage = reader.optionalInteger<std::int32_t>(node, "energy_usage");
  if (const YamlNode* hunger = node.find("hunger_times")) {
    std::array<std::int32_t, 8> times{};
    const auto items = reader.sequence(*hunger, "hunger_times", times.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
      times.at(i) = reader.integer<std::int32_t>(items[i]);
    }
    patch.hungerTimes = times;
  }
  return patch;
}

std::uint32_t clipId(YamlReader& reader, const YamlNode& at, std::string_view text) {
  std::uint32_t value = 0;
  const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (problem != std::errc{} || end != text.data() + text.size()) {
    reader.fail(at, "a clip must be an animation id");
  }
  return value;
}

void readPatch(YamlReader& reader, const YamlNode& node, std::string_view species,
               SpeciesPatch& patch) {
  reader.expectKeys(node, species, {},
                    {RequirementKey, GateKey, EvolvesFromKey, EvolvesToKey, StatsGainsKey, RaiseKey,
                     ExtraMovesKey, PartnerTypeKey, PartnerMovesKey, EffectTypeKey, ClipsKey,
                     FieldScaleKey, ExtraChartKey, ExtraLevelKey, TraitKey});
  if (const YamlNode* value = node.find(RequirementKey)) {
    patch.requirement = readRequirement(reader, *value, species);
  }
  if (const YamlNode* value = node.find(GateKey)) {
    patch.gate = readGate(reader, *value);
  }
  if (const YamlNode* value = node.find(EvolvesFromKey)) {
    patch.evolvesFrom = ids(reader, *value, EvolvesFromKey);
  }
  if (const YamlNode* value = node.find(EvolvesToKey)) {
    patch.evolvesTo = ids(reader, *value, EvolvesToKey);
  }
  if (const YamlNode* value = node.find(StatsGainsKey)) {
    if (value->find(CopyKey) != nullptr) {
      reader.expectKeys(*value, StatsGainsKey, {CopyKey});
      patch.statsGainsCopy = reader.text(reader.field(*value, CopyKey));
    } else {
      patch.statsGains = readStats(reader, *value, species);
    }
  }
  if (const YamlNode* value = node.find(RaiseKey)) {
    patch.raise = readRaise(reader, *value);
  }
  if (const YamlNode* value = node.find(ExtraMovesKey)) {
    if (value->isMapping()) {
      reader.expectKeys(*value, ExtraMovesKey, {CopyKey});
      patch.movesCopy = reader.text(reader.field(*value, CopyKey));
    } else {
      patch.moves = ids(reader, *value, ExtraMovesKey);
    }
  }
  if (const YamlNode* value = node.find(ExtraLevelKey)) {
    patch.level = reader.integer<std::int32_t>(*value);
    if (*patch.level < 1 || *patch.level > HighestExtraLevel) {
      reader.fail(*value, std::format("level must be from 1 to {}", HighestExtraLevel));
    }
  }
  if (const YamlNode* value = node.find(PartnerTypeKey)) {
    patch.partnerType = reader.integer<std::int32_t>(*value);
  }
  if (const YamlNode* value = node.find(PartnerMovesKey); value != nullptr && value->isMapping()) {
    for (const core::YamlEntry& entry : value->entries()) {
      reader.expectKeys(entry.value, entry.key, {}, {"power", "iframes"});
      patch.partnerMoves.insert_or_assign(
          entry.key,
          MoveOverride{.power = reader.optionalInteger<std::int32_t>(entry.value, "power"),
                       .iframes = reader.optionalInteger<std::int32_t>(entry.value, "iframes")});
    }
  }
  if (const YamlNode* value = node.find(EffectTypeKey)) {
    patch.effectType = reader.text(*value);
  }
  if (const YamlNode* value = node.find(ClipsKey); value != nullptr && value->isMapping()) {
    for (const core::YamlEntry& entry : value->entries()) {
      patch.clips.insert_or_assign(clipId(reader, entry.value, entry.key),
                                   reader.integer<std::uint32_t>(entry.value));
    }
  }
  if (const YamlNode* value = node.find(FieldScaleKey)) {
    patch.fieldScale = reader.number(*value);
  }
  if (const YamlNode* value = node.find(TraitKey)) {
    patch.trait = reader.text(*value);
  }
  if (const YamlNode* value = node.find(ExtraChartKey)) {
    reader.expectKeys(*value, ExtraChartKey, {"x", "y", "icon", "palette"});
    patch.chart =
        ChartCell{.x = reader.integer<std::int32_t>(reader.field(*value, "x")),
                  .y = reader.integer<std::int32_t>(reader.field(*value, "y")),
                  .icon = reader.text(reader.field(*value, "icon")),
                  .palette = reader.integer<std::int32_t>(reader.field(*value, "palette"))};
  }
}

// A field of the Mega step's entry replaces the same field of species_extra's.
void overlay(SpeciesPatch& base, SpeciesPatch over) {
  if (over.requirement) {
    base.requirement = std::move(over.requirement);
  }
  if (over.gate) {
    base.gate = std::move(over.gate);
  }
  if (over.evolvesFrom) {
    base.evolvesFrom = std::move(over.evolvesFrom);
  }
  if (over.evolvesTo) {
    base.evolvesTo = std::move(over.evolvesTo);
  }
  if (over.statsGains || over.statsGainsCopy) {
    base.statsGains = std::move(over.statsGains);
    base.statsGainsCopy = std::move(over.statsGainsCopy);
  }
  if (over.raise) {
    base.raise = std::move(over.raise);
  }
  if (!over.moves.empty()) {
    base.moves = std::move(over.moves);
  }
  if (over.movesCopy) {
    base.movesCopy = std::move(over.movesCopy);
  }
  if (over.level) {
    base.level = over.level;
  }
  if (over.partnerType) {
    base.partnerType = over.partnerType;
  }
  for (auto& [move, value] : over.partnerMoves) {
    base.partnerMoves.insert_or_assign(move, value);
  }
  if (over.effectType) {
    base.effectType = std::move(over.effectType);
  }
  for (const auto& [clip, value] : over.clips) {
    base.clips.insert_or_assign(clip, value);
  }
  if (over.fieldScale) {
    base.fieldScale = over.fieldScale;
  }
  if (over.chart) {
    base.chart = std::move(over.chart);
  }
  if (over.trait) {
    base.trait = std::move(over.trait);
  }
}

void readSpecies(YamlReader& reader, const YamlNode& root, SpeciesExtra& extra) {
  const YamlNode* species = root.find(SpeciesKey);
  if (species == nullptr) {
    return;
  }
  if (!species->isMapping()) {
    reader.fail(*species, "species must be a mapping of species ids");
    return;
  }
  for (const core::YamlEntry& entry : species->entries()) {
    SpeciesPatch patch;
    readPatch(reader, entry.value, entry.key, patch);
    if (const auto found = extra.species.find(entry.key); found != extra.species.end()) {
      overlay(found->second, std::move(patch));
    } else {
      extra.species.emplace(entry.key, std::move(patch));
    }
  }
}

core::Result<void> readExtraSection(const Section& section, SpeciesExtra& extra) {
  YamlReader reader;
  const YamlNode& root = section.node;
  reader.expectKeys(root, section.name, {}, {SpeciesKey, ExtraPrizesKey});
  readSpecies(reader, root, extra);
  extra.extraPrizes = root.find(ExtraPrizesKey) != nullptr;
  return reader.finish(std::monostate{}, section.file).transform([](auto) {});
}

core::Result<void> readMegaSection(const Section& section, SpeciesExtra& extra) {
  YamlReader reader;
  const YamlNode& root = section.node;
  reader.expectKeys(root, section.name,
                    {CheckHoursKey, LifetimeHoursKey, TamerLevelChanceKey, MegaKey}, {SpeciesKey});
  MegaStep step{.checkHours = reader.integer<std::int32_t>(reader.field(root, CheckHoursKey)),
                .lifetimeHours = reader.integer<std::int32_t>(reader.field(root, LifetimeHoursKey)),
                .tamerLevelChance =
                    reader.integer<std::int32_t>(reader.field(root, TamerLevelChanceKey)),
                .mega = ids(reader, reader.field(root, MegaKey), MegaKey)};
  readSpecies(reader, root, extra);
  extra.megaStep = std::move(step);
  return reader.finish(std::monostate{}, section.file).transform([](auto) {});
}

// An entry that only gives a trait is no fallback target.
bool onlyTrait(const YamlNode& entry) {
  return entry.isMapping() && entry.entries().size() == 1 && entry.find(TraitKey) != nullptr;
}

// all_species: patches only for the species no other section patches, as fallback targets, and the
// targets of its wake-up specials.
core::Result<void> readAllSection(const Section& section, SpeciesExtra& extra) {
  YamlReader reader;
  const YamlNode& root = section.node;
  reader.expectKeys(root, section.name, {}, {SpeciesKey, WakeUpKey});
  SpeciesExtra own;
  readSpecies(reader, root, own);
  const YamlNode* species = root.find(SpeciesKey);
  for (auto& [id, patch] : own.species) {
    const auto found = extra.species.find(id);
    if (found == extra.species.end()) {
      patch.yields = !onlyTrait(*species->find(id));
      extra.species.emplace(id, std::move(patch));
    } else if (!found->second.trait) {
      found->second.trait = std::move(patch.trait);
    }
  }
  if (const YamlNode* wakeUp = root.find(WakeUpKey)) {
    for (const YamlNode& rule : reader.sequence(*wakeUp, WakeUpKey)) {
      std::string target = reader.text(reader.field(rule, TargetKey));
      if (reader.ok() && !std::ranges::contains(extra.specialTargets, target)) {
        extra.specialTargets.push_back(std::move(target));
      }
    }
  }
  return reader.finish(std::monostate{}, section.file).transform([](auto) {});
}

} // namespace

const SpeciesPatch* SpeciesExtra::find(std::string_view id) const {
  const auto found = species.find(id);
  return found == species.end() ? nullptr : &found->second;
}

bool SpeciesExtra::isMega(std::string_view id) const {
  return megaStep && std::ranges::find(megaStep->mega, id) != megaStep->mega.end();
}

core::Result<SpeciesExtra> readSpeciesExtra(const Ruleset& ruleset) {
  SpeciesExtra extra;
  if (const Section* section = ruleset.section(SpeciesExtraSection)) {
    if (auto read = readExtraSection(*section, extra); !read) {
      return std::unexpected{read.error()};
    }
  }
  if (const Section* section = ruleset.section(MegaStepSection)) {
    if (auto read = readMegaSection(*section, extra); !read) {
      return std::unexpected{read.error()};
    }
  }
  if (const Section* section = ruleset.section(AllSpeciesSection)) {
    if (auto read = readAllSection(*section, extra); !read) {
      return std::unexpected{read.error()};
    }
  }
  return extra;
}

core::Result<std::vector<SlotTechnique>> readSlotTechniques(const Ruleset& ruleset) {
  std::vector<SlotTechnique> techniques;
  const Section* section = ruleset.section(BattleSection);
  const YamlNode* moves = section != nullptr ? section->node.find(ExtraMovesKey) : nullptr;
  const YamlNode* list = moves != nullptr ? moves->find(ExtraSlotTechniquesKey) : nullptr;
  if (list == nullptr) {
    return techniques;
  }
  YamlReader reader;
  for (const YamlNode& item : reader.sequence(*list, ExtraSlotTechniquesKey)) {
    if (!reader.expectKeys(item, ExtraSlotTechniquesKey, {SpeciesKey, SlotKey, MoveKey})) {
      break;
    }
    techniques.push_back({.species = reader.text(reader.field(item, SpeciesKey)),
                          .slot = reader.integer<std::int32_t>(reader.field(item, SlotKey)),
                          .move = reader.text(reader.field(item, MoveKey))});
  }
  return reader.finish(std::move(techniques), section->file);
}

core::Result<void> checkSpeciesExtraSection(const Section& section) {
  SpeciesExtra extra;
  if (section.name == MegaStepSection) {
    return readMegaSection(section, extra);
  }
  return section.name == AllSpeciesSection ? readAllSection(section, extra)
                                           : readExtraSection(section, extra);
}

} // namespace dwe::ruleset
