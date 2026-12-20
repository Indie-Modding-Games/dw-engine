#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>
#include <RulesetRandom.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The poop cleanup and the carer score (an engine improvement, the option poop_cleanup, on by
// default; apps/docs/modules/game/carer.md): the player scoops the partner's piles into a bag,
// empties it into trash bins, and earns points, levels, prizes and achievements. Nothing here
// touches the partner's care: the session applies the prizes and keeps the original's poop rules as
// they are.
namespace dwe::game::carer {

inline constexpr std::string_view CarerSectionName = "poop_care";

// What a prize or a gift can be besides fixed items, in the order a gift tries them.
enum class GiftKind : std::uint8_t { MissingCard, EvolutionItem, RareItem };

struct ItemCount {
  std::string item;
  std::int32_t count = 1;

  friend bool operator==(const ItemCount&, const ItemCount&) = default;
};

struct WeightedItem {
  std::string item;
  std::int32_t weight = 1;
};

struct Points {
  std::int32_t scoop = 0;
  std::int32_t fastBonus = 0;
  std::int32_t fastWithinMinutes = 0;
  std::int32_t thrown = 0;
  std::int32_t fullBagBonus = 0;
  std::int32_t leftPenalty = 0;
  std::int32_t leftPenaltyCap = 0;
};

// Prizes: fixed items, gifts drawn when the level, the streak or the achievement is reached, and
// the extras: bits for the player and happiness for the partner.
struct Prize {
  std::vector<ItemCount> items;
  std::vector<GiftKind> gifts;
  std::int32_t bits = 0;
  std::int32_t happiness = 0;
};

struct Level {
  std::string id;
  std::int32_t from = 0;
  Prize prize;
  // From this level on: the bag's size and the title.
  std::optional<std::int32_t> bagSize;
  bool title = false;
  // The chance in 100 that a recruited resident praises the player, and that a praise comes with a
  // gift.
  std::int32_t praisePercent = 0;
  std::int32_t giftPercent = 0;
};

struct Streak {
  std::int32_t days = 0;
  Prize prize;
};

struct PraiseRules {
  // How near a resident the player passes, in world units, for it to speak; a resident gives one
  // gift a day at most.
  std::int32_t reach = 0;
  std::int32_t variants = 1;
  std::int32_t giftsPerDay = 2;
  // The prefixes of the ids of the maps where residents live (File City outside and its houses).
  std::vector<std::string> maps{};
};

struct AchievementRules {
  std::int32_t handsOn = 10;
  std::int32_t sweeper = 50;
  std::int32_t hero = 100;
  std::int32_t tidyDays = 3;
  std::int32_t cleanCity = 10;
  // Each achievement's reward, by its id.
  std::map<std::string, Prize, std::less<>> rewards{};
};

struct CarerRules {
  std::string kitItem;
  std::int32_t bagSize = 5;
  Points points;
  std::vector<Level> levels;
  std::vector<Streak> streaks;
  std::vector<WeightedItem> rareItems;
  PraiseRules praise;
  AchievementRules achievements;
};

core::Result<CarerRules> parseCarerRules(const ruleset::Section& section);

// An achievement's reward, or nullptr.
[[nodiscard]] const Prize* achievementReward(const CarerRules& rules, std::string_view id);

// The achievements' ids (text keys poop_care.achievement.<id>).
namespace achievement {
inline constexpr std::string_view FirstScoop = "first_scoop";
inline constexpr std::string_view HandsOn = "hands_on";
inline constexpr std::string_view Sweeper = "sweeper";
inline constexpr std::string_view Hero = "cleanup_hero";
inline constexpr std::string_view FullBag = "full_bag";
inline constexpr std::string_view CleanCity = "clean_city";
inline constexpr std::string_view SpotlessDay = "spotless_day";
inline constexpr std::string_view GoodNeighbour = "good_neighbour";
inline constexpr std::string_view TidyDigimon = "tidy_digimon";
inline constexpr std::string_view AlwaysClean = "always_clean";
} // namespace achievement

// The player's achievements and the partner's, in the list screen's order.
inline constexpr std::array<std::string_view, 8> TamerAchievements{
    achievement::FirstScoop,  achievement::HandsOn,      achievement::Sweeper,
    achievement::Hero,        achievement::FullBag,      achievement::CleanCity,
    achievement::SpotlessDay, achievement::GoodNeighbour};
inline constexpr std::array<std::string_view, 2> PartnerAchievements{achievement::TidyDigimon,
                                                                     achievement::AlwaysClean};

// A pile the player's partner left, while it lies on the ground.
struct OwnPile {
  std::string map;
  std::int32_t x = 0;
  std::int32_t y = 0;
  // The game minute it was left at (minuteOf).
  std::int64_t dropped = 0;

  friend bool operator==(const OwnPile&, const OwnPile&) = default;
};

// The achievements of one partner's life, and the ones its earlier lives kept.
struct PartnerAwards {
  std::set<std::string> achievements;
  std::int32_t cleanDays = 0;
  std::int32_t dropped = 0;
  std::int32_t scooped = 0;

  friend bool operator==(const PartnerAwards&, const PartnerAwards&) = default;
};

struct LegacyAward {
  std::string species;
  std::int32_t life = 0;
  std::string achievement;

  friend bool operator==(const LegacyAward&, const LegacyAward&) = default;
};

// The praises and gifts of one game day.
struct PraiseDay {
  std::int64_t day = -1;
  std::set<std::int32_t> spoken;
  std::set<std::int32_t> gifted;
  std::int32_t gifts = 0;

  friend bool operator==(const PraiseDay&, const PraiseDay&) = default;
};

// Everything the save keeps of the improvement.
struct CarerRecord {
  std::int32_t score = 0;
  std::int32_t bag = 0;
  std::int32_t scooped = 0;
  bool kitGiven = false;
  // The highest level whose prizes were given (0, the first level, has none).
  std::int32_t levelClaimed = 0;
  std::set<std::string> achievements;
  // The achievements whose rewards were given; the rest are given once on load.
  std::set<std::string> rewarded{};
  std::set<std::string> binsUsed;
  std::int32_t cityThrows = 0;
  std::vector<OwnPile> piles;
  std::int32_t cleanStreak = 0;
  // Whether the day under way was played from its start, so it can be spotless.
  bool wholeDay = true;
  std::int32_t life = 1;
  PartnerAwards partner;
  std::vector<LegacyAward> legacy;
  PraiseDay praise;
  std::uint64_t random = 0;

  friend bool operator==(const CarerRecord&, const CarerRecord&) = default;
};

// A fresh record whose draws start from the playthrough's seed.
[[nodiscard]] CarerRecord newRecord(std::uint64_t gameSeed);

// The game minute of a time, counted from year 0.
[[nodiscard]] std::int64_t minuteOf(std::int32_t year, std::int32_t day, std::int32_t hour,
                                    std::int32_t minute, std::int32_t daysPerYear);

// The level of a score (its index in the rules), and how far the score is toward the next one, 0
// to 1 (1 at the last).
[[nodiscard]] std::size_t levelOf(const CarerRules& rules, std::int32_t score);
[[nodiscard]] float levelProgress(const CarerRules& rules, std::int32_t score);
[[nodiscard]] std::int32_t bagCapacity(const CarerRules& rules, const CarerRecord& record);
[[nodiscard]] bool hasTitle(const CarerRules& rules, const CarerRecord& record);

// How far the record is toward an achievement that counts something (piles, bags, clean days),
// with the progress capped at the goal; nullopt for one that has no counter.
struct AchievementProgress {
  std::int32_t progress = 0;
  std::int32_t goal = 0;

  friend bool operator==(const AchievementProgress&, const AchievementProgress&) = default;
};
[[nodiscard]] std::optional<AchievementProgress>
achievementProgress(const CarerRules& rules, const CarerRecord& record, std::string_view id);

// What a change gave: the points (negative for a penalty), the achievements unlocked, the streak
// reached and whether the bag was full.
struct Outcome {
  std::int32_t points = 0;
  std::vector<std::string> achievements;
  std::vector<std::string> partnerAchievements;
  std::optional<std::int32_t> streak;
  bool bagFull = false;
  std::int32_t emptied = 0;
};

// The partner left a pile on the ground.
void noteDropped(CarerRecord& record, OwnPile pile);

// The player scoops the pile on (map, x, y): `own` when the player's partner left it, else another
// player's partner did (co-op). Nothing with the bag full.
Outcome scoop(CarerRecord& record, const CarerRules& rules, std::string_view map, std::int32_t x,
              std::int32_t y, std::int64_t now, bool own);

// The player empties the bag into a bin; `cityBins` are the ids of every File City bin.
Outcome throwAway(CarerRecord& record, const CarerRules& rules, std::string_view bin,
                  std::span<const std::string> cityBins);

// The own piles gone from the ground some other way (eaten, written over) are forgotten: `onGround`
// says whether a pile still lies there.
template <typename OnGround>
void forgetGone(CarerRecord& record, OnGround onGround) {
  std::erase_if(record.piles, [&](const OwnPile& pile) { return !onGround(pile); });
}

// A game day ended with `left` of the partner's piles on the ground.
Outcome endDay(CarerRecord& record, const CarerRules& rules, std::int32_t left);

// The partner's life ended: its achievements go to the legacy list with its species.
Outcome endLife(CarerRecord& record, std::string_view species);

// What the adapter can give besides the fixed items.
struct GiftPool {
  std::vector<std::int32_t> missingCards;
  std::vector<std::string> evolutionItems;
};

// One thing given: an item (and its count) or a card.
struct Given {
  std::optional<ItemCount> item;
  std::optional<std::int32_t> card;
  GiftKind kind = GiftKind::RareItem;

  friend bool operator==(const Given&, const Given&) = default;
};

// Draws a gift of `kind`, falling back to the next kinds in order (card, evolution item, rare item)
// when the pool has none; what is drawn leaves the pool. Nothing only without rare items.
std::optional<Given> drawGift(CarerRecord& record, const CarerRules& rules, GiftPool& pool,
                              GiftKind kind);

// A prize's fixed items and gifts.
std::vector<Given> givePrize(CarerRecord& record, const CarerRules& rules, const Prize& prize,
                             GiftPool& pool);

// The prizes of the levels reached and not yet claimed, each claimed once: (level, its prize's
// things).
struct LevelPrize {
  std::size_t level = 0;
  std::vector<Given> given;
  std::int32_t bits = 0;
  std::int32_t happiness = 0;
};
std::vector<LevelPrize> claimLevels(CarerRecord& record, const CarerRules& rules, GiftPool& pool);

// A streak's prize, when `outcome` reached one.
std::optional<LevelPrize> claimStreak(CarerRecord& record, const CarerRules& rules,
                                      const Outcome& outcome, GiftPool& pool);

// A recruited resident (by species number) the player passes near on `day`: whether it praises (its
// line's variant) and whether a gift comes with it. Each resident speaks once a day at most.
struct Praise {
  std::int32_t variant = 0;
  bool gift = false;
};
std::optional<Praise> meetResident(CarerRecord& record, const CarerRules& rules,
                                   std::int32_t resident, std::int64_t day);

} // namespace dwe::game::carer
