#include <Carer.hpp>
#include <CarerMessages.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace dwe::game::carer {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view KitKey = "kit";
constexpr std::string_view BagSizeKey = "bag_size";
constexpr std::string_view PointsKey = "points";
constexpr std::string_view ScoopKey = "scoop";
constexpr std::string_view FastBonusKey = "fast_bonus";
constexpr std::string_view FastWithinKey = "fast_within_minutes";
constexpr std::string_view ThrowKey = "throw";
constexpr std::string_view FullBagKey = "full_bag_bonus";
constexpr std::string_view LeftPenaltyKey = "left_penalty";
constexpr std::string_view LeftCapKey = "left_penalty_cap";
constexpr std::string_view LevelsKey = "levels";
constexpr std::string_view IdKey = "id";
constexpr std::string_view FromKey = "from";
constexpr std::string_view PrizeKey = "prize";
constexpr std::string_view TitleKey = "title";
constexpr std::string_view PraisePercentKey = "praise_percent";
constexpr std::string_view GiftPercentKey = "gift_percent";
constexpr std::string_view ItemsKey = "items";
constexpr std::string_view ItemKey = "item";
constexpr std::string_view CountKey = "count";
constexpr std::string_view GiftsKey = "gifts";
constexpr std::string_view HappinessKey = "happiness";
constexpr std::string_view StreaksKey = "streaks";
constexpr std::string_view DaysKey = "days";
constexpr std::string_view RareItemsKey = "rare_items";
constexpr std::string_view WeightKey = "weight";
constexpr std::string_view PraiseKey = "praise";
constexpr std::string_view ReachKey = "reach";
constexpr std::string_view VariantsKey = "variants";
constexpr std::string_view PerDayKey = "gifts_per_day";
constexpr std::string_view MapsKey = "maps";
constexpr std::string_view AchievementsKey = "achievements";
constexpr std::string_view HandsOnKey = "hands_on";
constexpr std::string_view SweeperKey = "sweeper";
constexpr std::string_view HeroKey = "hero";
constexpr std::string_view TidyDaysKey = "tidy_days";
constexpr std::string_view CleanCityKey = "clean_city";
constexpr std::string_view RewardsKey = "rewards";
constexpr std::string_view BitsKey = "bits";

constexpr std::int32_t RulesHundred = 100;

std::int32_t positive(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode& node = reader.field(root, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && value <= 0) {
    reader.fail(node, core::formatMessage(messages::NotPositive, key));
  }
  return value;
}

std::int32_t notNegative(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode& node = reader.field(root, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && value < 0) {
    reader.fail(node, core::formatMessage(messages::Negative, key));
  }
  return value;
}

std::int32_t percent(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode* node = root.find(key);
  if (node == nullptr) {
    return 0;
  }
  const auto value = reader.integer<std::int32_t>(*node);
  if (reader.ok() && (value < 0 || value > RulesHundred)) {
    reader.fail(*node, core::formatMessage(messages::NotPercent, key));
  }
  return value;
}

std::optional<GiftKind> giftKind(std::string_view text) {
  if (text == "missing_card") {
    return GiftKind::MissingCard;
  }
  if (text == "evolution_item") {
    return GiftKind::EvolutionItem;
  }
  if (text == "rare_item") {
    return GiftKind::RareItem;
  }
  return std::nullopt;
}

Prize readPrize(YamlReader& reader, const YamlNode& node) {
  Prize prize;
  if (!reader.expectKeys(node, messages::PrizeText, {},
                         {ItemsKey, GiftsKey, BitsKey, HappinessKey})) {
    return prize;
  }
  if (const YamlNode* items = node.find(ItemsKey)) {
    for (const YamlNode& entry : reader.sequence(*items, ItemsKey)) {
      if (!reader.expectKeys(entry, messages::ItemText, {ItemKey}, {CountKey})) {
        break;
      }
      ItemCount item{.item = reader.text(reader.field(entry, ItemKey))};
      if (entry.find(CountKey) != nullptr) {
        item.count = positive(reader, entry, CountKey);
      }
      prize.items.push_back(std::move(item));
    }
  }
  if (const YamlNode* gifts = node.find(GiftsKey)) {
    for (const YamlNode& entry : reader.sequence(*gifts, GiftsKey)) {
      const std::string text = reader.text(entry);
      const std::optional<GiftKind> kind = giftKind(text);
      if (!kind) {
        reader.fail(entry, core::formatMessage(messages::UnknownGift, text));
        break;
      }
      prize.gifts.push_back(*kind);
    }
  }
  if (node.find(BitsKey) != nullptr) {
    prize.bits = notNegative(reader, node, BitsKey);
  }
  if (node.find(HappinessKey) != nullptr) {
    prize.happiness = notNegative(reader, node, HappinessKey);
  }
  return prize;
}

void readPoints(YamlReader& reader, const YamlNode& root, CarerRules& rules) {
  const YamlNode& node = reader.field(root, PointsKey);
  if (!reader.expectKeys(node, messages::PointsText,
                         {ScoopKey, FastBonusKey, FastWithinKey, ThrowKey, FullBagKey,
                          LeftPenaltyKey, LeftCapKey})) {
    return;
  }
  rules.points = {.scoop = notNegative(reader, node, ScoopKey),
                  .fastBonus = notNegative(reader, node, FastBonusKey),
                  .fastWithinMinutes = notNegative(reader, node, FastWithinKey),
                  .thrown = notNegative(reader, node, ThrowKey),
                  .fullBagBonus = notNegative(reader, node, FullBagKey),
                  .leftPenalty = notNegative(reader, node, LeftPenaltyKey),
                  .leftPenaltyCap = notNegative(reader, node, LeftCapKey)};
}

void readLevels(YamlReader& reader, const YamlNode& root, CarerRules& rules) {
  for (const YamlNode& entry : reader.sequence(reader.field(root, LevelsKey), LevelsKey)) {
    if (!reader.expectKeys(entry, messages::LevelText, {IdKey, FromKey},
                           {PrizeKey, BagSizeKey, TitleKey, PraisePercentKey, GiftPercentKey})) {
      return;
    }
    Level level;
    level.id = reader.text(reader.field(entry, IdKey));
    level.from = notNegative(reader, entry, FromKey);
    if (const YamlNode* prize = entry.find(PrizeKey)) {
      level.prize = readPrize(reader, *prize);
    }
    if (entry.find(BagSizeKey) != nullptr) {
      level.bagSize = positive(reader, entry, BagSizeKey);
    }
    if (const YamlNode* title = entry.find(TitleKey)) {
      level.title = reader.boolean(*title);
    }
    level.praisePercent = percent(reader, entry, PraisePercentKey);
    level.giftPercent = percent(reader, entry, GiftPercentKey);
    rules.levels.push_back(std::move(level));
  }
}

void readStreaks(YamlReader& reader, const YamlNode& root, CarerRules& rules) {
  for (const YamlNode& entry : reader.sequence(reader.field(root, StreaksKey), StreaksKey)) {
    if (!reader.expectKeys(entry, messages::StreakText, {DaysKey, PrizeKey})) {
      return;
    }
    rules.streaks.push_back({.days = positive(reader, entry, DaysKey),
                             .prize = readPrize(reader, reader.field(entry, PrizeKey))});
  }
}

void readRareItems(YamlReader& reader, const YamlNode& root, CarerRules& rules) {
  for (const YamlNode& entry : reader.sequence(reader.field(root, RareItemsKey), RareItemsKey)) {
    if (!reader.expectKeys(entry, messages::RareText, {ItemKey, WeightKey})) {
      return;
    }
    rules.rareItems.push_back({.item = reader.text(reader.field(entry, ItemKey)),
                               .weight = positive(reader, entry, WeightKey)});
  }
}

void readPraise(YamlReader& reader, const YamlNode& root, CarerRules& rules) {
  const YamlNode& node = reader.field(root, PraiseKey);
  if (!reader.expectKeys(node, messages::PraiseText, {ReachKey, VariantsKey, PerDayKey, MapsKey})) {
    return;
  }
  rules.praise.reach = positive(reader, node, ReachKey);
  rules.praise.variants = positive(reader, node, VariantsKey);
  rules.praise.giftsPerDay = notNegative(reader, node, PerDayKey);
  for (const YamlNode& entry : reader.sequence(reader.field(node, MapsKey), MapsKey)) {
    rules.praise.maps.push_back(reader.text(entry));
  }
}

void readAchievements(YamlReader& reader, const YamlNode& root, CarerRules& rules) {
  const YamlNode& node = reader.field(root, AchievementsKey);
  if (!reader.expectKeys(node, messages::AchievementsText,
                         {HandsOnKey, SweeperKey, HeroKey, TidyDaysKey, CleanCityKey},
                         {RewardsKey})) {
    return;
  }
  rules.achievements.handsOn = positive(reader, node, HandsOnKey);
  rules.achievements.sweeper = positive(reader, node, SweeperKey);
  rules.achievements.hero = positive(reader, node, HeroKey);
  rules.achievements.tidyDays = positive(reader, node, TidyDaysKey);
  rules.achievements.cleanCity = positive(reader, node, CleanCityKey);
  const YamlNode* rewards = node.find(RewardsKey);
  if (rewards == nullptr) {
    return;
  }
  if (!rewards->isMapping()) {
    reader.fail(*rewards, std::string{messages::RewardsText});
    return;
  }
  for (const core::YamlEntry& entry : rewards->entries()) {
    const bool known =
        std::ranges::find(TamerAchievements, entry.key) != TamerAchievements.end() ||
        std::ranges::find(PartnerAchievements, entry.key) != PartnerAchievements.end();
    if (!known) {
      reader.fail(entry.value, core::formatMessage(messages::UnknownAchievement, entry.key));
      return;
    }
    rules.achievements.rewards.insert_or_assign(entry.key, readPrize(reader, entry.value));
  }
}

core::Result<void> validate(const CarerRules& rules, std::string_view file) {
  if (rules.levels.empty()) {
    return core::fail(core::formatMessage(messages::NoLevels, file));
  }
  if (rules.levels.front().from != 0) {
    return core::fail(core::formatMessage(messages::FirstLevel, file));
  }
  for (std::size_t index = 1; index < rules.levels.size(); ++index) {
    const Level& level = rules.levels[index];
    if (level.from <= rules.levels[index - 1].from) {
      return core::fail(core::formatMessage(messages::LevelOrder, file, level.id, level.from));
    }
  }
  for (std::size_t index = 1; index < rules.streaks.size(); ++index) {
    if (rules.streaks[index].days <= rules.streaks[index - 1].days) {
      return core::fail(
          core::formatMessage(messages::StreakOrder, file, rules.streaks[index].days));
    }
  }
  if (rules.rareItems.empty()) {
    return core::fail(core::formatMessage(messages::NoRareItems, file));
  }
  return {};
}

} // namespace

core::Result<CarerRules> parseCarerRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::SectionText,
                         {KitKey, BagSizeKey, PointsKey, LevelsKey, StreaksKey, RareItemsKey,
                          PraiseKey, AchievementsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  CarerRules rules;
  rules.kitItem = reader.text(reader.field(root, KitKey));
  rules.bagSize = positive(reader, root, BagSizeKey);
  readPoints(reader, root, rules);
  readLevels(reader, root, rules);
  readStreaks(reader, root, rules);
  readRareItems(reader, root, rules);
  readPraise(reader, root, rules);
  readAchievements(reader, root, rules);
  if (!reader.ok()) {
    return std::unexpected{reader.error(section.file)};
  }
  if (auto valid = validate(rules, section.file); !valid) {
    return std::unexpected{valid.error()};
  }
  return rules;
}

} // namespace dwe::game::carer
