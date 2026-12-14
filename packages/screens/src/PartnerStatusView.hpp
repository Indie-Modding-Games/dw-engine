#pragma once

#include <BattleCombatant.hpp>
#include <NameKeys.hpp>
#include <PartnerMoves.hpp>
#include <PartnerView.hpp>
#include <ScreenSettings.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The settings of the partner's status page (ui/partner_menu/document), which refreshes on
// PartnerRevisionSetting.
inline constexpr std::string_view PartnerRevisionSetting = "partner.revision";
inline constexpr std::string_view PartnerNameSetting = "partner.name";
// The name the player gave the partner (PARTNER_ENTITY.name), empty when none.
inline constexpr std::string_view PartnerNicknameSetting = "partner.nickname";
inline constexpr std::string_view PartnerAgeSetting = "partner.age";
inline constexpr std::string_view PartnerWeightSetting = "partner.weight";
inline constexpr std::string_view PartnerLivesSetting = "partner.lives";
inline constexpr std::string_view PartnerHpSetting = "partner.hp";
inline constexpr std::string_view PartnerMaxHpSetting = "partner.max_hp";
inline constexpr std::string_view PartnerMpSetting = "partner.mp";
inline constexpr std::string_view PartnerMaxMpSetting = "partner.max_mp";
inline constexpr std::string_view PartnerPoolList = "partner.pool";
inline constexpr std::string_view PartnerStatList = "partner.stat";
inline constexpr std::string_view PartnerMeterList = "partner.meter";
inline constexpr std::string_view PartnerConditionList = "partner.condition";
// What the original keeps hidden, for the page's extras (the status_extras option): the tiredness
// bar (partner.tiredness.label, .value, .min, .max) and the count of care mistakes.
inline constexpr std::string_view PartnerTirednessSetting = "partner.tiredness";
inline constexpr std::string_view PartnerCareMistakesSetting = "partner.care_mistakes";
// More of the extras: the battles fought, the hours of life left, the evolution counter and the
// hours its level checks from (-1 for a level that never evolves on its own), and the hours it is
// awake today, from waking up to getting sleepy.
inline constexpr std::string_view PartnerBattlesSetting = "partner.battles";
inline constexpr std::string_view PartnerLifetimeSetting = "partner.lifetime_hours";
inline constexpr std::string_view PartnerEvolutionHoursSetting = "partner.evolution.hours";
inline constexpr std::string_view PartnerEvolutionCheckSetting = "partner.evolution.check_hours";
// The evolution timer info (the evolution_timer_info option): the hours until the level's check,
// 0 once it is due and -1 for a level that never checks, and whether the life left is short.
inline constexpr std::string_view PartnerEvolutionLeftSetting = "partner.evolution.hours_left";
inline constexpr std::string_view PartnerLifeShortSetting = "partner.life_short";
// At most this many hours of life left are short whatever the evolution still needs.
inline constexpr std::int32_t ShortLifeHours = 24;
inline constexpr std::string_view PartnerWakeHourSetting = "partner.awake.wake_hour";
inline constexpr std::string_view PartnerWakeMinuteSetting = "partner.awake.wake_minute";
inline constexpr std::string_view PartnerSleepyHourSetting = "partner.awake.sleepy_hour";
inline constexpr std::string_view PartnerSleepyMinuteSetting = "partner.awake.sleepy_minute";
// The key of the name of the species' favourite food (RAISE_DATA.favoriteFood), empty for a species
// without one; the page shows it with the favorite_food option.
inline constexpr std::string_view PartnerFavoriteFoodSetting = "partner.favorite_food";

// A bar of the status page: its label, value and range. A two-tone bar fills its whole width once
// from the minimum to the middle of the range, then fills it again in a second colour from the
// middle to the maximum (game_menu.c: renderDigimonStatsView draws happiness and discipline so).
struct MeterView {
  std::string labelKey;
  std::int32_t value = 0;
  std::int32_t min = 0;
  std::int32_t max = 0;
  bool twoTone = false;

  friend bool operator==(const MeterView&, const MeterView&) = default;
};

// The rest of the status page's extras: the battles fought (they count for evolution), the hours
// of life left (remainingLifetime), the evolution counter (evoTimer) with the hours its level
// checks from, and today's waking hours (wakeUpHour to sleepyHour).
struct PartnerLifeView {
  std::int32_t battles = 0;
  std::int32_t lifetimeHours = 0;
  std::int32_t evolutionHours = 0;
  std::optional<std::int32_t> evolutionCheckHours;
  std::int32_t wakeHour = 0;
  std::int32_t wakeMinute = 0;
  std::int32_t sleepyHour = 0;
  std::int32_t sleepyMinute = 0;
};

// What the status page shows, in the original's order (game_menu.c: renderDigimonStatsView): the
// name, age and weight; HP and MP, now and at most, with a bar of the maximum; offense, defense,
// speed and brain; the lives; the conditions; and the bars of happiness, discipline and the virus.
struct TechniqueView {
  std::string nameKey;
  std::int32_t power = 0;
  std::int32_t mpCost = 0;
  std::int32_t range = 0;
  std::int32_t effect = 0;
  // The partner's boosted technique (apps/docs/modules/game/battle.md, «Boosted techniques»).
  bool boosted = false;
};

struct TechniqueChoiceView {
  std::optional<TechniqueView> technique;
  bool available = false;
  bool equipped = false;
  bool known = false;
  std::int32_t speciesSlot = -1;
  std::int32_t special = -1;
};

// The species' table facts the page shows: its specials, its type and its level (DigimonRow::level,
// 1 Fresh to 6 Mega, the stage the page names).
struct SpeciesTraitsView {
  std::array<std::optional<std::int32_t>, 3> specials{};
  std::int32_t type = 0;
  std::int32_t level = 0;
};

struct PartnerStatusView {
  // The species' name key and the partner's own name (game_menu.c: drawDigimonStatsStrings draws
  // both).
  std::string nameKey;
  std::string nickname;
  SpeciesTraitsView traits{};
  std::int32_t activePattern = -1;
  std::int32_t ageDays = 0;
  std::int32_t weight = 0;
  std::int32_t lives = 0;
  std::int32_t hp = 0;
  std::int32_t maxHp = 0;
  std::int32_t mp = 0;
  std::int32_t maxMp = 0;
  // The bars of HP and MP: their maximums over 9999, as the original draws them under the numbers.
  std::array<MeterView, 2> pools;
  // Offense, defense, speed and brain, with the original's labels (main.stat_labels).
  std::array<MeterView, 4> stats;
  std::vector<MeterView> meters;
  // Extras the original does not show (the page draws them with the status_extras option): the
  // tiredness, 0 to 100, as a plain bar, and the care mistakes made with this partner.
  MeterView tiredness;
  std::int32_t careMistakes = 0;
  PartnerLifeView life;
  // The key of the favourite food's name; empty for a species without one.
  std::string favoriteFoodKey;
  // The keys of the conditions it has (partner_menu.condition.<name>).
  std::vector<std::string> conditionKeys;
  std::array<TechniqueChoiceView, 56> techniqueChoices{};
  bool canFinishTechniqueEdit = false;
  // Three techniques and the finisher: catalog data that combat also uses.
  std::array<std::optional<TechniqueView>, game::battle::EquippedSlots> techniques{};
};

[[nodiscard]] PartnerStatusView partnerStatusViewOf(const session::PartnerView& partner,
                                                    const NameKeys& names);

// The hours until the evolution check of a counter at `hours` against a level that checks from
// `checkHours`, never below 0; nothing for a level that never checks.
[[nodiscard]] std::optional<std::int32_t>
evolutionHoursLeft(std::int32_t hours, std::optional<std::int32_t> checkHours);
// Whether `lifetimeHours` of life left are short: fewer than the hours the evolution still waits
// (the life runs out first), or at most ShortLifeHours.
[[nodiscard]] bool lifeIsShort(std::int32_t lifetimeHours, std::optional<std::int32_t> hoursLeft);

// The partner's own variants of a technique (Combatant::moveVariants), its boosted one included,
// replace the table's power and MP cost.
[[nodiscard]] std::array<std::optional<TechniqueView>, game::battle::EquippedSlots>
equippedTechniqueViewsOf(const game::battle::Combatant& partner,
                         const game::battle::MoveCatalog& catalog, const NameKeys& names);

void setProfileSpecies(PartnerStatusView& view, const assets::DigimonRow& species,
                       std::int32_t activePattern);

// The partner's favourite food (session::InventoryAdapter::favoriteFood), none for a species
// without one.
void setFavoriteFood(PartnerStatusView& view, std::optional<std::string_view> item,
                     const NameKeys& names);

void setTechniqueChoices(PartnerStatusView& view, const assets::DigimonRow& species,
                         const session::PartnerMoves& moves,
                         const game::battle::MoveCatalog& catalog,
                         const game::battle::MoveVariants& variants, const NameKeys& names);

[[nodiscard]] ScreenSettings settingsOf(const PartnerStatusView& view);

} // namespace dwe::screens
