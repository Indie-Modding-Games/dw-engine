#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <SpeciesExtra.hpp>
#include <Traits.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace dwe::ruleset {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::int32_t Percent = 100;
constexpr std::int32_t HighestTraitLevel = 6;
constexpr std::string_view TraitText = "a trait";
constexpr std::string_view EffectsKey = "effects";
constexpr std::string_view LowHpDamageKey = "low_hp_damage_percent";
constexpr std::string_view LowHpBelowKey = "low_hp_below_percent";
constexpr std::string_view CriticalKey = "critical_chance_percent";
constexpr std::string_view ImmunityKey = "status_immunity";

struct IntegerEffect {
  std::string_view key;
  std::int32_t TraitEffects::* field;
};

constexpr std::array IntegerEffects{
    IntegerEffect{"food_fill_percent", &TraitEffects::foodFillPercent},
    IntegerEffect{"training_tiredness_percent", &TraitEffects::trainingTirednessPercent},
    IntegerEffect{"sickness_chance_percent", &TraitEffects::sicknessChancePercent},
    IntegerEffect{"injury_chance_percent", &TraitEffects::injuryChancePercent},
    IntegerEffect{"sleep_later_hours", &TraitEffects::sleepLaterHours},
    IntegerEffect{"learn_roll_bonus", &TraitEffects::learnRollBonus},
    IntegerEffect{"toilet_interval_percent", &TraitEffects::toiletIntervalPercent},
    IntegerEffect{"happiness_loss_percent", &TraitEffects::happinessLossPercent},
    IntegerEffect{"first_hit_damage_percent", &TraitEffects::firstHitDamagePercent},
    IntegerEffect{"versus_damage_percent", &TraitEffects::versusDamagePercent},
    IntegerEffect{"status_chance_percent", &TraitEffects::statusChancePercent},
    IntegerEffect{"melee_damage_percent", &TraitEffects::meleeDamagePercent},
    IntegerEffect{"ranged_damage_percent", &TraitEffects::rangedDamagePercent},
    IntegerEffect{"area_damage_percent", &TraitEffects::areaDamagePercent},
    IntegerEffect{"damage_taken_percent", &TraitEffects::damageTakenPercent},
    IntegerEffect{"status_duration_percent", &TraitEffects::statusDurationPercent},
    IntegerEffect{"mp_cost_percent", &TraitEffects::mpCostPercent},
    IntegerEffect{"enemy_accuracy_points", &TraitEffects::enemyAccuracyPoints},
};

struct StatusName {
  std::string_view name;
  bool StatusImmunity::* flag;
};

constexpr std::array StatusNames{
    StatusName{"poison", &StatusImmunity::poison},
    StatusName{"confusion", &StatusImmunity::confusion},
    StatusName{"stun", &StatusImmunity::stun},
    StatusName{"flatten", &StatusImmunity::flatten},
};

bool knownEffect(std::string_view key) {
  return key == LowHpDamageKey || key == LowHpBelowKey || key == CriticalKey ||
         key == ImmunityKey || std::ranges::contains(IntegerEffects, key, &IntegerEffect::key);
}

StatusImmunity readImmunity(YamlReader& reader, const YamlNode& node) {
  StatusImmunity immunity;
  for (const YamlNode& item : reader.sequence(node, ImmunityKey)) {
    const std::string name = reader.text(item);
    const auto status = std::ranges::find(StatusNames, name, &StatusName::name);
    if (status == StatusNames.end()) {
      reader.fail(item, core::formatMessage(
                            "unknown status '{}' (poison, confusion, stun, flatten)", name));
    } else {
      immunity.*(status->flag) = true;
    }
  }
  return immunity;
}

TraitEffects readEffects(YamlReader& reader, const YamlNode& node) {
  TraitEffects effects;
  if (!node.isMapping()) {
    reader.fail(node, "effects must be a mapping");
    return effects;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    if (!knownEffect(entry.key)) {
      reader.fail(entry.value, core::formatMessage("unknown effect '{}'", entry.key));
    }
  }
  for (const IntegerEffect& effect : IntegerEffects) {
    effects.*(effect.field) = reader.optionalInteger<std::int32_t>(node, effect.key).value_or(0);
  }
  const auto lowDamage = reader.optionalInteger<std::int32_t>(node, LowHpDamageKey);
  const auto lowBelow = reader.optionalInteger<std::int32_t>(node, LowHpBelowKey);
  if (lowDamage.has_value() != lowBelow.has_value()) {
    reader.fail(node, "low_hp_damage_percent and low_hp_below_percent go together");
  } else if (lowDamage) {
    effects.lowHp.push_back({.belowPercent = *lowBelow, .damagePercent = *lowDamage});
  }
  effects.criticalChancePercent = reader.optionalInteger<std::int32_t>(node, CriticalKey);
  if (const YamlNode* immunity = node.find(ImmunityKey)) {
    effects.statusImmunity = readImmunity(reader, *immunity);
  }
  return effects;
}

Trait readTrait(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, TraitText, {"id", EffectsKey}, {"until_level"})) {
    return {};
  }
  Trait trait{.id = reader.text(reader.field(node, "id")),
              .untilLevel = reader.optionalInteger<std::int32_t>(node, "until_level"),
              .effects = readEffects(reader, reader.field(node, EffectsKey))};
  if (reader.ok() && trait.untilLevel &&
      (*trait.untilLevel < 1 || *trait.untilLevel > HighestTraitLevel)) {
    reader.fail(*node.find("until_level"),
                core::formatMessage("until_level must be from 1 to {}", HighestTraitLevel));
  }
  return trait;
}

void addEffects(TraitEffects& sum, const TraitEffects& more) {
  for (const IntegerEffect& effect : IntegerEffects) {
    sum.*(effect.field) += more.*(effect.field);
  }
  sum.lowHp.insert(sum.lowHp.end(), more.lowHp.begin(), more.lowHp.end());
  if (more.criticalChancePercent) {
    sum.criticalChancePercent =
        std::max(sum.criticalChancePercent.value_or(0), *more.criticalChancePercent);
  }
  for (const StatusName& status : StatusNames) {
    sum.statusImmunity.*(status.flag) |= more.statusImmunity.*(status.flag);
  }
}

} // namespace

const Trait* TraitRules::find(std::string_view id) const {
  const auto found = std::ranges::find(traits, id, &Trait::id);
  return found == traits.end() ? nullptr : &*found;
}

const Trait* TraitRules::traitOf(std::string_view species) const {
  const auto found = speciesTraits.find(species);
  return found == speciesTraits.end() ? nullptr : find(found->second);
}

core::Result<TraitRules> readTraitRules(const Section& section) {
  YamlReader reader;
  TraitRules rules;
  if (!reader.expectKeys(section.node, TraitsSection, {TraitsSection})) {
    return std::unexpected{reader.error(section.file)};
  }
  for (const YamlNode& item :
       reader.sequence(reader.field(section.node, TraitsSection), TraitsSection)) {
    Trait trait = readTrait(reader, item);
    if (reader.ok() && rules.find(trait.id) != nullptr) {
      reader.fail(item, core::formatMessage("trait '{}' is listed twice", trait.id));
    }
    rules.traits.push_back(std::move(trait));
  }
  return reader.finish(std::move(rules), section.file);
}

core::Result<TraitRules> readTraitRules(const Ruleset& ruleset) {
  if (ruleset.section(TraitsSection) == nullptr) {
    return TraitRules{};
  }
  auto extra = readSpeciesExtra(ruleset);
  if (!extra) {
    return std::unexpected{extra.error()};
  }
  return readTraitRules(ruleset, *extra);
}

core::Result<TraitRules> readTraitRules(const Ruleset& ruleset, const SpeciesExtra& extra) {
  const Section* section = ruleset.section(TraitsSection);
  if (section == nullptr) {
    return TraitRules{};
  }
  auto rules = readTraitRules(*section);
  if (!rules) {
    return rules;
  }
  for (const auto& [species, patch] : extra.species) {
    if (!patch.trait) {
      continue;
    }
    if (rules->find(*patch.trait) == nullptr) {
      return core::fail(core::formatMessage("{}: species '{}' has trait '{}', which {} lacks",
                                            ruleset.id(), species, *patch.trait, section->file));
    }
    rules->speciesTraits.insert_or_assign(species, *patch.trait);
  }
  return rules;
}

core::Result<void> checkTraitsSection(const Section& section) {
  return readTraitRules(section).transform([](const TraitRules&) {});
}

std::vector<TraitInForce> traitsInForce(const TraitRules& rules, std::span<const std::string> forms,
                                        std::int32_t level) {
  std::vector<TraitInForce> found;
  for (const std::string& form : forms) {
    const Trait* trait = rules.traitOf(form);
    if (trait == nullptr || !trait->holdsAt(level) ||
        std::ranges::any_of(
            found, [trait](const TraitInForce& held) { return held.trait.id == trait->id; })) {
      continue;
    }
    found.push_back({.trait = *trait, .species = form});
  }
  return found;
}

TraitEffects combinedEffects(std::span<const TraitInForce> traits) {
  TraitEffects sum;
  for (const TraitInForce& held : traits) {
    addEffects(sum, held.trait.effects);
  }
  return sum;
}

TraitEffects speciesEffects(const TraitRules& rules, std::string_view species, std::int32_t level) {
  const Trait* trait = rules.traitOf(species);
  return trait != nullptr && trait->holdsAt(level) ? trait->effects : TraitEffects{};
}

std::int32_t withPercent(std::int32_t value, std::int32_t percent) {
  const std::int64_t scaled = std::int64_t{value} * (Percent + percent);
  const std::int64_t half = Percent / 2;
  return static_cast<std::int32_t>(scaled >= 0 ? (scaled + half) / Percent
                                               : (scaled - half) / Percent);
}

} // namespace dwe::ruleset
