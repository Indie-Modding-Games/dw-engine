#include "care/ToiletRulesYaml.hpp"

#include <PartnerMessages.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "section_reading.hpp"

namespace dwe::game::partner {

namespace {

using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;
using namespace reading;

constexpr std::string_view PoopStepKey = "poop_step_minutes";
constexpr std::string_view UrgeOffsetKey = "urge_discipline_offset";
constexpr std::string_view ToiletUrgeFramesKey = "urge_frames_per_hundred";
constexpr std::string_view ToiletHappinessKey = "toilet_happiness";
constexpr std::string_view ToiletDisciplineKey = "toilet_discipline";
constexpr std::string_view WildHappinessKey = "wild_happiness";
constexpr std::string_view WildDisciplineKey = "wild_discipline";
constexpr std::string_view WildTamerKey = "wild_tamer_level_percent";
constexpr std::string_view WeightLossRollKey = "weight_loss_roll";
constexpr std::string_view WeightLossDivisorKey = "weight_loss_divisor";
constexpr std::string_view VirusBarLimitKey = "virus_bar_limit";
constexpr std::string_view VirusFormKey = "virus_form";
constexpr std::string_view PoopEatersKey = "poop_eaters";
constexpr std::string_view EatingKey = "eating";
constexpr std::string_view EatingLargestKey = "eating_largest";
constexpr std::string_view PilesPerMapKey = "piles_per_map";
constexpr std::string_view PilesTotalKey = "piles_total";
constexpr std::string_view BelowSizeKey = "below_size";
constexpr std::string_view HpDivisorKey = "hp_divisor";
constexpr std::string_view MpDivisorKey = "mp_divisor";
constexpr std::string_view ToiletWeightKey = "weight";
constexpr std::string_view CurePercentKey = "cure_percent";

PoopMeal readMeal(YamlReader& reader, const YamlNode& node, bool largest) {
  if (largest) {
    if (!reader.expectKeys(node, messages::PoopMealText,
                           {HpDivisorKey, MpDivisorKey, ToiletWeightKey, CurePercentKey})) {
      return {};
    }
  } else if (!reader.expectKeys(
                 node, messages::PoopMealText,
                 {BelowSizeKey, HpDivisorKey, MpDivisorKey, ToiletWeightKey, CurePercentKey})) {
    return {};
  }
  return {.belowSize = largest ? 0 : positive(reader, node, BelowSizeKey),
          .hpDivisor = positive(reader, node, HpDivisorKey),
          .mpDivisor = positive(reader, node, MpDivisorKey),
          .weight = integer(reader, node, ToiletWeightKey),
          .curePercent = nonNegative(reader, node, CurePercentKey)};
}

std::vector<std::string> readNames(YamlReader& reader, const YamlNode& parent,
                                   std::string_view key) {
  std::vector<std::string> names;
  const YamlNode& node = reader.field(parent, key);
  if (!reader.ok()) {
    return names;
  }
  for (const YamlNode& item : reader.sequence(node, key)) {
    names.push_back(reader.text(item));
  }
  return names;
}

} // namespace

ToiletRules readToiletRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = nullptr;
  if (!group(reader, root, ToiletRulesKey,
             {PoopStepKey, UrgeOffsetKey, ToiletUrgeFramesKey, ToiletHappinessKey,
              ToiletDisciplineKey, WildHappinessKey, WildDisciplineKey, WildTamerKey,
              WeightLossRollKey, WeightLossDivisorKey, VirusBarLimitKey, VirusFormKey,
              PoopEatersKey, EatingKey, EatingLargestKey, PilesPerMapKey, PilesTotalKey},
             node)) {
    return {};
  }
  ToiletRules rules;
  rules.poopStepMinutes = positive(reader, *node, PoopStepKey);
  rules.urgeDisciplineOffset = integer(reader, *node, UrgeOffsetKey);
  rules.urgeFramesPerHundred = nonNegative(reader, *node, ToiletUrgeFramesKey);
  rules.toilet = {.happiness = integer(reader, *node, ToiletHappinessKey),
                  .discipline = integer(reader, *node, ToiletDisciplineKey)};
  rules.wild = {.happiness = integer(reader, *node, WildHappinessKey),
                .discipline = integer(reader, *node, WildDisciplineKey)};
  rules.wildTamerLevelPercent = nonNegative(reader, *node, WildTamerKey);
  rules.weightLossRoll = nonNegative(reader, *node, WeightLossRollKey);
  rules.weightLossDivisor = positive(reader, *node, WeightLossDivisorKey);
  rules.virusBarLimit = positive(reader, *node, VirusBarLimitKey);
  const YamlNode& form = reader.field(*node, VirusFormKey);
  rules.virusForm = reader.ok() ? reader.text(form) : std::string{};
  rules.poopEaters = readNames(reader, *node, PoopEatersKey);
  const YamlNode& eating = reader.field(*node, EatingKey);
  if (reader.ok()) {
    for (const YamlNode& meal : reader.sequence(eating, EatingKey)) {
      rules.eating.push_back(readMeal(reader, meal, false));
      if (reader.ok() && rules.eating.size() > 1 &&
          rules.eating.back().belowSize <= rules.eating[rules.eating.size() - 2].belowSize) {
        reader.fail(meal, messages::EatingNotRising);
      }
    }
  }
  const YamlNode& largest = reader.field(*node, EatingLargestKey);
  if (reader.ok()) {
    rules.eatingLargest = readMeal(reader, largest, true);
  }
  rules.pilesPerMap = positive(reader, *node, PilesPerMapKey);
  rules.pilesTotal = positive(reader, *node, PilesTotalKey);
  return rules;
}

} // namespace dwe::game::partner
