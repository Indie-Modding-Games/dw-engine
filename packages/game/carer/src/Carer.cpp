#include <Carer.hpp>

#include <algorithm>
#include <numeric>
#include <ranges>
#include <utility>

namespace dwe::game::carer {

namespace {

constexpr std::int64_t MinutesPerHour = 60;
constexpr std::int64_t HoursPerDay = 24;
constexpr std::int32_t CarerHundred = 100;
constexpr std::uint64_t SeedMix = 0x9E3779B97F4A7C15ULL;

void unlock(CarerRecord& record, Outcome& outcome, std::string_view id) {
  if (record.achievements.emplace(id).second) {
    outcome.achievements.emplace_back(id);
  }
}

void unlockPartner(CarerRecord& record, Outcome& outcome, std::string_view id) {
  if (record.partner.achievements.emplace(id).second) {
    outcome.partnerAchievements.emplace_back(id);
  }
}

void addPoints(CarerRecord& record, Outcome& outcome, std::int32_t points) {
  const std::int32_t before = record.score;
  record.score = std::max(0, record.score + points);
  outcome.points += record.score - before;
}

// A draw of the record's own sequence, so the game's other draws stay as they are.
std::uint32_t below(CarerRecord& record, std::uint32_t limit) {
  ruleset::Random random{0};
  random.restoreState(record.random);
  const auto value = static_cast<std::uint32_t>(random.below(static_cast<std::int32_t>(limit)));
  record.random = random.state();
  return value;
}

} // namespace

const Prize* achievementReward(const CarerRules& rules, std::string_view id) {
  const auto found = rules.achievements.rewards.find(id);
  return found == rules.achievements.rewards.end() ? nullptr : &found->second;
}

CarerRecord newRecord(std::uint64_t gameSeed) {
  CarerRecord record;
  record.random = ruleset::Random{gameSeed ^ SeedMix}.state();
  return record;
}

std::int64_t minuteOf(std::int32_t year, std::int32_t day, std::int32_t hour, std::int32_t minute,
                      std::int32_t daysPerYear) {
  const std::int64_t days = (static_cast<std::int64_t>(year) * daysPerYear) + day;
  return (((days * HoursPerDay) + hour) * MinutesPerHour) + minute;
}

std::size_t levelOf(const CarerRules& rules, std::int32_t score) {
  std::size_t level = 0;
  for (std::size_t index = 0; index < rules.levels.size(); ++index) {
    if (score >= rules.levels[index].from) {
      level = index;
    }
  }
  return level;
}

float levelProgress(const CarerRules& rules, std::int32_t score) {
  const std::size_t level = levelOf(rules, score);
  if (level + 1 >= rules.levels.size()) {
    return 1.0F;
  }
  const std::int32_t from = rules.levels[level].from;
  const std::int32_t to = rules.levels[level + 1].from;
  return static_cast<float>(score - from) / static_cast<float>(to - from);
}

std::int32_t bagCapacity(const CarerRules& rules, const CarerRecord& record) {
  std::int32_t size = rules.bagSize;
  for (std::size_t index = 1;
       index <= static_cast<std::size_t>(record.levelClaimed) && index < rules.levels.size();
       ++index) {
    size = rules.levels[index].bagSize.value_or(size);
  }
  return size;
}

bool hasTitle(const CarerRules& rules, const CarerRecord& record) {
  for (std::size_t index = 1;
       index <= static_cast<std::size_t>(record.levelClaimed) && index < rules.levels.size();
       ++index) {
    if (rules.levels[index].title) {
      return true;
    }
  }
  return false;
}

std::optional<AchievementProgress>
achievementProgress(const CarerRules& rules, const CarerRecord& record, std::string_view id) {
  const auto counted = [](std::int32_t progress, std::int32_t goal) {
    return AchievementProgress{.progress = std::clamp(progress, 0, goal), .goal = goal};
  };
  const AchievementRules& goals = rules.achievements;
  if (id == achievement::HandsOn) {
    return counted(record.scooped, goals.handsOn);
  }
  if (id == achievement::Sweeper) {
    return counted(record.scooped, goals.sweeper);
  }
  if (id == achievement::Hero) {
    return counted(record.scooped, goals.hero);
  }
  if (id == achievement::CleanCity) {
    return counted(record.cityThrows, goals.cleanCity);
  }
  if (id == achievement::TidyDigimon) {
    return counted(record.partner.cleanDays, goals.tidyDays);
  }
  if (id == achievement::AlwaysClean && record.partner.dropped > 0) {
    return counted(record.partner.scooped, record.partner.dropped);
  }
  return std::nullopt;
}

void noteDropped(CarerRecord& record, OwnPile pile) {
  std::erase_if(record.piles, [&](const OwnPile& own) {
    return own.map == pile.map && own.x == pile.x && own.y == pile.y;
  });
  record.piles.push_back(std::move(pile));
  ++record.partner.dropped;
}

Outcome scoop(CarerRecord& record, const CarerRules& rules, std::string_view map, std::int32_t x,
              std::int32_t y, std::int64_t now, bool own) {
  Outcome outcome;
  if (record.bag >= bagCapacity(rules, record)) {
    outcome.bagFull = true;
    return outcome;
  }
  ++record.bag;
  ++record.scooped;
  std::int32_t points = rules.points.scoop;
  const auto found = std::ranges::find_if(record.piles, [&](const OwnPile& pile) {
    return pile.map == map && pile.x == x && pile.y == y;
  });
  if (found != record.piles.end()) {
    if (now - found->dropped <= rules.points.fastWithinMinutes) {
      points += rules.points.fastBonus;
    }
    record.piles.erase(found);
    ++record.partner.scooped;
  }
  addPoints(record, outcome, points);
  unlock(record, outcome, achievement::FirstScoop);
  if (record.scooped >= rules.achievements.handsOn) {
    unlock(record, outcome, achievement::HandsOn);
  }
  if (record.scooped >= rules.achievements.sweeper) {
    unlock(record, outcome, achievement::Sweeper);
  }
  if (record.scooped >= rules.achievements.hero) {
    unlock(record, outcome, achievement::Hero);
  }
  if (!own) {
    unlock(record, outcome, achievement::GoodNeighbour);
  }
  outcome.bagFull = record.bag >= bagCapacity(rules, record);
  return outcome;
}

Outcome throwAway(CarerRecord& record, const CarerRules& rules, std::string_view bin,
                  std::span<const std::string> cityBins) {
  Outcome outcome;
  if (record.bag <= 0) {
    return outcome;
  }
  outcome.emptied = std::exchange(record.bag, 0);
  std::int32_t points = outcome.emptied * rules.points.thrown;
  if (outcome.emptied >= rules.bagSize) {
    points += rules.points.fullBagBonus;
    unlock(record, outcome, achievement::FullBag);
  }
  addPoints(record, outcome, points);
  if (std::ranges::find(cityBins, bin) != cityBins.end()) {
    record.binsUsed.emplace(bin);
    if (++record.cityThrows >= rules.achievements.cleanCity) {
      unlock(record, outcome, achievement::CleanCity);
    }
  }
  return outcome;
}

Outcome endDay(CarerRecord& record, const CarerRules& rules, std::int32_t left) {
  Outcome outcome;
  if (left > 0) {
    addPoints(record, outcome,
              -std::min(left * rules.points.leftPenalty, rules.points.leftPenaltyCap));
    record.cleanStreak = 0;
    record.partner.cleanDays = 0;
  } else if (record.wholeDay) {
    unlock(record, outcome, achievement::SpotlessDay);
    ++record.cleanStreak;
    ++record.partner.cleanDays;
    if (record.partner.cleanDays >= rules.achievements.tidyDays) {
      unlockPartner(record, outcome, achievement::TidyDigimon);
    }
    if (std::ranges::any_of(rules.streaks, [&](const Streak& streak) {
          return streak.days == record.cleanStreak;
        })) {
      outcome.streak = record.cleanStreak;
    }
    if (!rules.streaks.empty() && record.cleanStreak >= rules.streaks.back().days) {
      record.cleanStreak = 0;
    }
  }
  record.wholeDay = true;
  return outcome;
}

Outcome endLife(CarerRecord& record, std::string_view species) {
  Outcome outcome;
  if (record.partner.dropped > 0 && record.partner.scooped >= record.partner.dropped) {
    unlockPartner(record, outcome, achievement::AlwaysClean);
  }
  for (const std::string& id : record.partner.achievements) {
    record.legacy.push_back(
        {.species = std::string{species}, .life = record.life, .achievement = id});
  }
  record.partner = {};
  ++record.life;
  return outcome;
}

std::optional<Given> drawGift(CarerRecord& record, const CarerRules& rules, GiftPool& pool,
                              GiftKind kind) {
  if (kind == GiftKind::MissingCard && !pool.missingCards.empty()) {
    const auto pick = below(record, static_cast<std::uint32_t>(pool.missingCards.size()));
    const std::int32_t card = pool.missingCards[pick];
    pool.missingCards.erase(pool.missingCards.begin() + pick);
    return Given{.item = std::nullopt, .card = card, .kind = GiftKind::MissingCard};
  }
  if (kind != GiftKind::RareItem && !pool.evolutionItems.empty()) {
    const auto pick = below(record, static_cast<std::uint32_t>(pool.evolutionItems.size()));
    std::string item = std::move(pool.evolutionItems[pick]);
    pool.evolutionItems.erase(pool.evolutionItems.begin() + pick);
    return Given{.item = ItemCount{.item = std::move(item), .count = 1},
                 .card = std::nullopt,
                 .kind = GiftKind::EvolutionItem};
  }
  const std::int32_t total =
      std::accumulate(rules.rareItems.begin(), rules.rareItems.end(), 0,
                      [](std::int32_t sum, const WeightedItem& item) { return sum + item.weight; });
  if (total <= 0) {
    return std::nullopt;
  }
  auto roll = static_cast<std::int32_t>(below(record, static_cast<std::uint32_t>(total)));
  for (const WeightedItem& item : rules.rareItems) {
    if (roll < item.weight) {
      return Given{.item = ItemCount{.item = item.item, .count = 1},
                   .card = std::nullopt,
                   .kind = GiftKind::RareItem};
    }
    roll -= item.weight;
  }
  return std::nullopt;
}

std::vector<Given> givePrize(CarerRecord& record, const CarerRules& rules, const Prize& prize,
                             GiftPool& pool) {
  std::vector<Given> given;
  for (const GiftKind kind : prize.gifts) {
    if (auto gift = drawGift(record, rules, pool, kind)) {
      given.push_back(std::move(*gift));
    }
  }
  for (const ItemCount& item : prize.items) {
    given.push_back({.item = item, .card = std::nullopt, .kind = GiftKind::RareItem});
  }
  return given;
}

std::vector<LevelPrize> claimLevels(CarerRecord& record, const CarerRules& rules, GiftPool& pool) {
  std::vector<LevelPrize> prizes;
  const auto reached = static_cast<std::int32_t>(levelOf(rules, record.score));
  while (record.levelClaimed < reached) {
    ++record.levelClaimed;
    const Level& level = rules.levels[static_cast<std::size_t>(record.levelClaimed)];
    prizes.push_back({.level = static_cast<std::size_t>(record.levelClaimed),
                      .given = givePrize(record, rules, level.prize, pool),
                      .bits = level.prize.bits,
                      .happiness = level.prize.happiness});
  }
  return prizes;
}

std::optional<LevelPrize> claimStreak(CarerRecord& record, const CarerRules& rules,
                                      const Outcome& outcome, GiftPool& pool) {
  if (!outcome.streak) {
    return std::nullopt;
  }
  const auto found = std::ranges::find_if(
      rules.streaks, [&](const Streak& streak) { return streak.days == *outcome.streak; });
  if (found == rules.streaks.end()) {
    return std::nullopt;
  }
  return LevelPrize{.level = static_cast<std::size_t>(found - rules.streaks.begin()),
                    .given = givePrize(record, rules, found->prize, pool),
                    .bits = found->prize.bits,
                    .happiness = found->prize.happiness};
}

std::optional<Praise> meetResident(CarerRecord& record, const CarerRules& rules,
                                   std::int32_t resident, std::int64_t day) {
  if (record.praise.day != day) {
    record.praise = PraiseDay{};
    record.praise.day = day;
  }
  const Level& level = rules.levels[levelOf(rules, record.score)];
  if (level.praisePercent <= 0 || !record.praise.spoken.insert(resident).second) {
    return std::nullopt;
  }
  if (static_cast<std::int32_t>(below(record, CarerHundred)) >= level.praisePercent) {
    return std::nullopt;
  }
  Praise praise{.variant = static_cast<std::int32_t>(
                    below(record, static_cast<std::uint32_t>(std::max(rules.praise.variants, 1))))};
  const bool room =
      record.praise.gifts < rules.praise.giftsPerDay && !record.praise.gifted.contains(resident);
  if (room && static_cast<std::int32_t>(below(record, CarerHundred)) < level.giftPercent) {
    praise.gift = true;
    record.praise.gifted.insert(resident);
    ++record.praise.gifts;
  }
  return praise;
}

} // namespace dwe::game::carer
