#include <PartnerStatusView.hpp>
#include <TechniquePages.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::screens {
namespace {

using game::partner::Condition;
using game::partner::Stat;

// The scale of the stat bars of the status page (game_menu.c: renderDigimonStatsView): a full bar
// is 999.
constexpr std::int32_t StatBarMax = 999;

// The scale of the HP and MP bars of the same page: a full bar is a maximum of 9999
// (renderDigimonStatsBar(maxHp, 9999, ...)); the bar shows the maximum, not what is left.
constexpr std::int32_t PoolBarMax = 9999;

constexpr std::array<Stat, 2> PoolStats{Stat::Hp, Stat::Mp};
constexpr std::array<Stat, 4> BarStats{Stat::Offense, Stat::Defense, Stat::Speed, Stat::Brain};

// The bars below the stats, in the original's order, with the texts of their labels.
constexpr std::string_view HappinessLabel = "partner_menu.happiness";
constexpr std::string_view DisciplineLabel = "partner_menu.discipline";
constexpr std::string_view VirusLabel = "partner_menu.virus";
constexpr std::string_view TirednessLabel = "partner_menu.tiredness";

constexpr std::array<std::pair<Condition, std::string_view>, game::partner::ConditionCount>
    ConditionLabels{{
        {Condition::Sleepy, "partner_menu.condition.sleepy"},
        {Condition::Tired, "partner_menu.condition.tired"},
        {Condition::Hungry, "partner_menu.condition.hungry"},
        {Condition::NeedsToilet, "partner_menu.condition.needs_toilet"},
        {Condition::Sulking, "partner_menu.condition.sulking"},
        {Condition::Injured, "partner_menu.condition.injured"},
        {Condition::Sick, "partner_menu.condition.sick"},
    }};

constexpr std::string_view LabelField = "label";
constexpr std::string_view ValueField = "value";
constexpr std::string_view MinField = "min";
constexpr std::string_view MaxField = "max";
constexpr std::string_view TwoToneField = "two_tone";
constexpr std::string_view KeyField = "key";
// The evolution check's hours of a level that never evolves on its own.
constexpr std::int32_t NoCheckHours = -1;

MeterView meterOf(std::string_view label, const session::CareMeter& meter, bool twoTone) {
  return {.labelKey = std::string{label},
          .value = meter.value,
          .min = meter.min,
          .max = meter.max,
          .twoTone = twoTone};
}

void addMeter(ScreenSettings& settings, std::string_view list, std::size_t index,
              const MeterView& meter) {
  settings.push_back({.name = listEntryName(list, index, LabelField), .value = meter.labelKey});
  settings.push_back(
      {.name = listEntryName(list, index, ValueField), .value = static_cast<double>(meter.value)});
  settings.push_back(
      {.name = listEntryName(list, index, MinField), .value = static_cast<double>(meter.min)});
  settings.push_back(
      {.name = listEntryName(list, index, MaxField), .value = static_cast<double>(meter.max)});
  settings.push_back({.name = listEntryName(list, index, TwoToneField), .value = meter.twoTone});
}

// A technique as the status screen shows it: its name and the numbers of its row.
TechniqueView techniqueViewOf(std::string nameKey, const game::battle::BattleMove& entry) {
  return {.nameKey = std::move(nameKey),
          .power = entry.power,
          .mpCost = entry.mpCost,
          .range = static_cast<std::int32_t>(entry.range),
          .effect = static_cast<std::int32_t>(entry.status),
          .boosted = entry.boosted};
}

} // namespace

std::optional<std::int32_t> evolutionHoursLeft(std::int32_t hours,
                                               std::optional<std::int32_t> checkHours) {
  if (!checkHours) {
    return std::nullopt;
  }
  return std::max(*checkHours - hours, 0);
}

bool lifeIsShort(std::int32_t lifetimeHours, std::optional<std::int32_t> hoursLeft) {
  return lifetimeHours <= ShortLifeHours || (hoursLeft && lifetimeHours < *hoursLeft);
}

PartnerStatusView partnerStatusViewOf(const session::PartnerView& partner, const NameKeys& names) {
  PartnerStatusView view{.nameKey = names.species(partner.species),
                         .nickname = partner.nickname,
                         .ageDays = partner.ageDays,
                         .weight = partner.meters.weight.value,
                         .lives = partner.lives,
                         .hp = partner.currentHp,
                         .maxHp = partner.stats[Stat::Hp],
                         .mp = partner.currentMp,
                         .maxMp = partner.stats[Stat::Mp],
                         .pools = {},
                         .stats = {},
                         .meters = {meterOf(HappinessLabel, partner.meters.happiness, true),
                                    meterOf(DisciplineLabel, partner.meters.discipline, true),
                                    meterOf(VirusLabel, partner.meters.virusBar, false)},
                         .tiredness = meterOf(TirednessLabel, partner.meters.tiredness, false),
                         .careMistakes = partner.record.careMistakes,
                         .life = {.battles = partner.record.battles,
                                  .lifetimeHours = partner.lifetimeHoursLeft,
                                  .evolutionHours = partner.record.evolutionHours,
                                  .evolutionCheckHours = std::nullopt,
                                  .wakeHour = partner.schedule.wakeHour,
                                  .wakeMinute = partner.schedule.wakeMinute,
                                  .sleepyHour = partner.schedule.sleepyHour,
                                  .sleepyMinute = partner.schedule.sleepyMinute},
                         .favoriteFoodKey = {},
                         .conditionKeys = {}};
  for (std::size_t index = 0; index < PoolStats.size(); ++index) {
    const Stat stat = PoolStats.at(index);
    view.pools.at(index) = {.labelKey =
                                mainLabelKey(StatLabelsBlock, static_cast<std::size_t>(stat)),
                            .value = partner.stats[stat],
                            .min = 0,
                            .max = PoolBarMax,
                            .twoTone = false};
  }
  for (std::size_t index = 0; index < BarStats.size(); ++index) {
    const Stat stat = BarStats.at(index);
    view.stats.at(index) = {.labelKey =
                                mainLabelKey(StatLabelsBlock, static_cast<std::size_t>(stat)),
                            .value = partner.stats[stat],
                            .min = 0,
                            .max = StatBarMax,
                            .twoTone = false};
  }
  for (const auto& [condition, label] : ConditionLabels) {
    if (partner.conditions.has(condition)) {
      view.conditionKeys.emplace_back(label);
    }
  }
  return view;
}

std::array<std::optional<TechniqueView>, game::battle::EquippedSlots>
equippedTechniqueViewsOf(const game::battle::Combatant& partner,
                         const game::battle::MoveCatalog& catalog, const NameKeys& names) {
  std::array<std::optional<TechniqueView>, game::battle::EquippedSlots> result{};
  for (std::size_t index = 0; index < partner.moves.size(); ++index) {
    if (!partner.moves[index])
      continue;
    const auto move = catalog.find(*partner.moves[index]);
    if (!move)
      continue;
    const auto variant = partner.moveVariants.find(*partner.moves[index]);
    const auto& entry = catalog.at(variant != partner.moveVariants.end() ? variant->second : *move);
    result[index] = techniqueViewOf(names.move(*move), entry);
  }
  return result;
}

void setProfileSpecies(PartnerStatusView& view, const assets::DigimonRow& species,
                       std::int32_t activePattern) {
  view.traits = {.specials = species.special, .type = species.type, .level = species.level};
  view.activePattern = activePattern;
}

void setFavoriteFood(PartnerStatusView& view, std::optional<std::string_view> item,
                     const NameKeys& names) {
  view.favoriteFoodKey = item ? names.item(*item) : std::string{};
}

namespace {

// A cell of the technique grid (the original's visual order of categories) and the catalog numbers
// it shows: its technique's and the variant that shares the cell, the same for most cells.
struct ChoiceCell {
  int canonical = 0;
  int variant = 0;

  [[nodiscard]] bool holds(int index) const { return index == canonical || index == variant; }
};

ChoiceCell choiceCellOf(std::size_t cell) {
  constexpr std::array<int, 7> Groups{0, 5, 1, 4, 2, 3, 6};
  const int group = Groups.at(cell / 8);
  const int canonical = group * 8 + static_cast<int>(cell % 8) + (group == 6 ? 1 : 0);
  return {.canonical = canonical,
          .variant = canonical == 44   ? 48
                     : canonical == 55 ? 57
                                       : canonical};
}

// The first slot of the species' move list that holds a technique (never a finisher).
void markSpeciesSlot(TechniqueChoiceView& choice, const assets::DigimonRow& species,
                     const game::battle::BattleMove& entry) {
  for (std::size_t slot = 0; slot < species.moves.size(); ++slot) {
    if (species.moves[slot] == entry.id &&
        (choice.speciesSlot < 0 || std::cmp_less(slot, choice.speciesSlot)) && !entry.finisher) {
      choice.speciesSlot = static_cast<std::int32_t>(slot);
    }
  }
}

// The cell's catalog entry (its own technique before the variant), whether the partner knows any
// of them and the species' slot of them.
std::optional<game::battle::MoveRef> scanCatalog(TechniqueChoiceView& choice, ChoiceCell cell,
                                                 const assets::DigimonRow& species,
                                                 const session::PartnerMoves& moves,
                                                 const game::battle::MoveCatalog& catalog) {
  std::optional<game::battle::MoveRef> selected;
  for (std::size_t ref = 0; ref < catalog.size(); ++ref) {
    const auto& entry = catalog.at(ref);
    if (!cell.holds(entry.index) || catalog.find(entry.id) != ref) {
      continue;
    }
    if (entry.index == cell.canonical || !selected) {
      selected = ref;
    }
    choice.known = choice.known || session::knowsTechnique(moves, catalog, entry.id);
    markSpeciesSlot(choice, species, entry);
  }
  return selected;
}

// The catalog entry of the species' move an equipped slot points at; none for an empty slot or one
// past the species' list.
std::optional<game::battle::MoveRef> equippedRef(std::optional<session::MoveSlot> slot,
                                                 const assets::DigimonRow& species,
                                                 const game::battle::MoveCatalog& catalog) {
  if (!slot || *slot < 0 || std::cmp_greater_equal(*slot, species.moves.size())) {
    return std::nullopt;
  }
  const auto& move = species.moves.at(static_cast<std::size_t>(*slot));
  return move ? catalog.find(*move) : std::nullopt;
}

// Whether one of the partner's equipped techniques sits in the cell.
bool equippedIn(ChoiceCell cell, const assets::DigimonRow& species,
                const session::PartnerMoves& moves, const game::battle::MoveCatalog& catalog) {
  return std::ranges::any_of(std::span{moves.equipped}.first(game::battle::FinisherSlot),
                             [&](std::optional<session::MoveSlot> slot) {
                               const auto ref = equippedRef(slot, species, catalog);
                               return ref && cell.holds(catalog.at(*ref).index);
                             });
}

TechniqueChoiceView choiceOf(ChoiceCell cell, const TechniqueSources& from) {
  TechniqueChoiceView choice;
  const game::battle::MoveCatalog& catalog = *from.catalog;
  const std::optional<game::battle::MoveRef> selected =
      scanCatalog(choice, cell, *from.species, *from.moves, catalog);
  if (!selected) {
    return choice;
  }
  const auto own = from.variants->find(catalog.at(*selected).id);
  const auto& entry = catalog.at(own != from.variants->end() ? own->second : *selected);
  choice.technique = techniqueViewOf(from.names->move(*selected), entry);
  choice.special = entry.special;
  choice.available = choice.known && choice.speciesSlot >= 0;
  choice.equipped = equippedIn(cell, *from.species, *from.moves, catalog);
  return choice;
}

} // namespace

void setTechniqueChoices(PartnerStatusView& view, const assets::DigimonRow& species,
                         const session::PartnerMoves& moves,
                         const game::battle::MoveCatalog& catalog,
                         const game::battle::MoveVariants& variants, const NameKeys& names) {
  const TechniqueSources from{.species = &species,
                              .moves = &moves,
                              .catalog = &catalog,
                              .variants = &variants,
                              .names = &names};
  view.techniqueChoices = {};
  for (std::size_t index = 0; index < view.techniqueChoices.size(); ++index) {
    view.techniqueChoices[index] = choiceOf(choiceCellOf(index), from);
  }
  view.canFinishTechniqueEdit = session::canFinishTechniqueEdit(moves, species, catalog);
}

TechniqueChoiceView techniqueChoiceOf(std::int32_t number, const TechniqueSources& from) {
  return choiceOf({.canonical = number, .variant = number}, from);
}

namespace {

void addProfile(ScreenSettings& settings, const PartnerStatusView& view) {
  settings.push_back(
      {.name = "partner.profile.type", .value = static_cast<double>(view.traits.type)});
  settings.push_back(
      {.name = "partner.profile.level", .value = static_cast<double>(view.traits.level)});
  settings.push_back(
      {.name = "partner.profile.active", .value = static_cast<double>(view.activePattern)});
  for (std::size_t index = 0; index < view.traits.specials.size(); ++index) {
    settings.push_back({.name = "partner.profile.special." + std::to_string(index),
                        .value = static_cast<double>(view.traits.specials[index].value_or(-1))});
  }
}

void addMeters(ScreenSettings& settings, const PartnerStatusView& view) {
  for (std::size_t index = 0; index < view.pools.size(); ++index) {
    addMeter(settings, PartnerPoolList, index, view.pools.at(index));
  }
  for (std::size_t index = 0; index < view.stats.size(); ++index) {
    addMeter(settings, PartnerStatList, index, view.stats.at(index));
  }
  settings.push_back(
      {.name = listCountName(PartnerMeterList), .value = static_cast<double>(view.meters.size())});
  for (std::size_t index = 0; index < view.meters.size(); ++index) {
    addMeter(settings, PartnerMeterList, index, view.meters[index]);
  }
}

void addTiredness(ScreenSettings& settings, const MeterView& tiredness) {
  const std::string name{PartnerTirednessSetting};
  settings.push_back({.name = name + ".label", .value = tiredness.labelKey});
  settings.push_back({.name = name + ".value", .value = static_cast<double>(tiredness.value)});
  settings.push_back({.name = name + ".min", .value = static_cast<double>(tiredness.min)});
  settings.push_back({.name = name + ".max", .value = static_cast<double>(tiredness.max)});
}

void addLife(ScreenSettings& settings, const PartnerLifeView& life) {
  const std::array<std::pair<std::string_view, std::int32_t>, 8> extras{{
      {PartnerBattlesSetting, life.battles},
      {PartnerLifetimeSetting, life.lifetimeHours},
      {PartnerEvolutionHoursSetting, life.evolutionHours},
      {PartnerEvolutionCheckSetting, life.evolutionCheckHours.value_or(NoCheckHours)},
      {PartnerWakeHourSetting, life.wakeHour},
      {PartnerWakeMinuteSetting, life.wakeMinute},
      {PartnerSleepyHourSetting, life.sleepyHour},
      {PartnerSleepyMinuteSetting, life.sleepyMinute},
  }};
  for (const auto& [name, value] : extras) {
    settings.push_back({.name = std::string{name}, .value = static_cast<double>(value)});
  }
  const auto left = evolutionHoursLeft(life.evolutionHours, life.evolutionCheckHours);
  settings.push_back({.name = std::string{PartnerEvolutionLeftSetting},
                      .value = static_cast<double>(left.value_or(NoCheckHours))});
  settings.push_back({.name = std::string{PartnerLifeShortSetting},
                      .value = lifeIsShort(life.lifetimeHours, left)});
}

void addTechniques(ScreenSettings& settings, const PartnerStatusView& view) {
  for (std::size_t index = 0; index < view.techniques.size(); ++index) {
    const auto& move = view.techniques[index];
    const auto base = std::string{"partner.technique."} + std::to_string(index) + ".";
    settings.push_back({.name = base + "empty", .value = !move.has_value()});
    settings.push_back({.name = base + "name", .value = move ? move->nameKey : std::string{}});
    settings.push_back(
        {.name = base + "power", .value = static_cast<double>(move ? move->power : 0)});
    settings.push_back(
        {.name = base + "mp", .value = static_cast<double>(move ? move->mpCost : 0)});
    settings.push_back(
        {.name = base + "range", .value = static_cast<double>(move ? move->range : 0)});
    settings.push_back(
        {.name = base + "effect", .value = static_cast<double>(move ? move->effect : 0)});
    settings.push_back({.name = base + "boosted", .value = move && move->boosted});
  }
  settings.push_back(
      {.name = "partner.technique.can_finish", .value = view.canFinishTechniqueEdit});
}

void addTechniqueChoice(ScreenSettings& settings, std::size_t index,
                        const TechniqueChoiceView& choice) {
  const auto base = std::string{"partner.technique.choice."} + std::to_string(index) + ".";
  const TechniqueView technique = choice.technique.value_or(TechniqueView{});
  settings.push_back({.name = base + "name", .value = technique.nameKey});
  settings.push_back({.name = base + "available", .value = choice.available});
  settings.push_back({.name = base + "equipped", .value = choice.equipped});
  settings.push_back({.name = base + "known", .value = choice.known});
  settings.push_back({.name = base + "power", .value = static_cast<double>(technique.power)});
  settings.push_back({.name = base + "mp", .value = static_cast<double>(technique.mpCost)});
  settings.push_back({.name = base + "range", .value = static_cast<double>(technique.range)});
  settings.push_back({.name = base + "effect", .value = static_cast<double>(technique.effect)});
  settings.push_back({.name = base + "slot", .value = static_cast<double>(choice.speciesSlot)});
  settings.push_back({.name = base + "special", .value = static_cast<double>(choice.special)});
  settings.push_back({.name = base + "boosted", .value = technique.boosted});
}

} // namespace

void addTechniqueChoiceSettings(ScreenSettings& settings, std::size_t index,
                                const TechniqueChoiceView& choice) {
  addTechniqueChoice(settings, index, choice);
}

ScreenSettings settingsOf(const PartnerStatusView& view) {
  ScreenSettings settings{
      {.name = std::string{PartnerNameSetting}, .value = view.nameKey},
      {.name = std::string{PartnerNicknameSetting}, .value = view.nickname},
      {.name = std::string{PartnerAgeSetting}, .value = static_cast<double>(view.ageDays)},
      {.name = std::string{PartnerWeightSetting}, .value = static_cast<double>(view.weight)},
      {.name = std::string{PartnerLivesSetting}, .value = static_cast<double>(view.lives)},
      {.name = std::string{PartnerHpSetting}, .value = static_cast<double>(view.hp)},
      {.name = std::string{PartnerMaxHpSetting}, .value = static_cast<double>(view.maxHp)},
      {.name = std::string{PartnerMpSetting}, .value = static_cast<double>(view.mp)},
      {.name = std::string{PartnerMaxMpSetting}, .value = static_cast<double>(view.maxMp)},
  };
  addProfile(settings, view);
  addMeters(settings, view);
  addTiredness(settings, view.tiredness);
  settings.push_back({.name = std::string{PartnerCareMistakesSetting},
                      .value = static_cast<double>(view.careMistakes)});
  settings.push_back(
      {.name = std::string{PartnerFavoriteFoodSetting}, .value = view.favoriteFoodKey});
  addLife(settings, view.life);
  settings.push_back({.name = listCountName(PartnerConditionList),
                      .value = static_cast<double>(view.conditionKeys.size())});
  for (std::size_t index = 0; index < view.conditionKeys.size(); ++index) {
    settings.push_back({.name = listEntryName(PartnerConditionList, index, KeyField),
                        .value = view.conditionKeys[index]});
  }
  addTechniques(settings, view);
  for (std::size_t index = 0; index < view.techniqueChoices.size(); ++index) {
    addTechniqueChoice(settings, index, view.techniqueChoices[index]);
  }
  return settings;
}

} // namespace dwe::screens
