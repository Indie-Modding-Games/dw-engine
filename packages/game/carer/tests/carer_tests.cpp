#include <Carer.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace dwe::game::carer;

constexpr std::int64_t Now = 10'000;
constexpr std::int32_t Apprentice = 1;
constexpr std::int32_t Master = 4;

std::string packText() {
  const auto bytes = dwe::assets::DiskFileSystem{}.readFile(
      std::filesystem::path{DWE_GAME_PACK} / "rules" / "original" / "poop_care.yaml");
  REQUIRE(bytes);
  return {reinterpret_cast<const char*>(bytes->data()), bytes->size()};
}

dwe::core::Result<CarerRules> parsed(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node);
  return parseCarerRules(
      {.name = "poop_care", .owner = "test", .file = "poop_care.yaml", .node = *node});
}

CarerRules packRules() {
  auto rules = parsed(packText());
  REQUIRE_MESSAGE(rules, (rules ? std::string{} : rules.error().message));
  return *rules;
}

std::string replaced(std::string text, std::string_view from, std::string_view to) {
  const std::size_t at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

bool has(const std::vector<std::string>& ids, std::string_view id) {
  return std::ranges::find(ids, id) != ids.end();
}

Outcome scoopOwn(CarerRecord& record, const CarerRules& rules, std::int32_t x, std::int64_t dropped,
                 std::int64_t now) {
  noteDropped(record, {.map = "twna01", .x = x, .y = 0, .dropped = dropped});
  return scoop(record, rules, "twna01", x, 0, now, true);
}

void fillBag(CarerRecord& record, const CarerRules& rules, std::int32_t piles) {
  for (std::int32_t pile = 0; pile < piles; ++pile) {
    scoop(record, rules, "mayo01", pile, 1, Now, true);
  }
}

const std::vector<std::string> CityBins{"city_toilet", "city_plaza", "city_jijimon"};

} // namespace

TEST_CASE("the pack's poop_care rules read as documented") {
  const CarerRules rules = packRules();
  CHECK(rules.kitItem == "game:poop_kit");
  CHECK(rules.bagSize == 5);
  CHECK(rules.points.scoop == 10);
  CHECK(rules.points.fastBonus == 5);
  CHECK(rules.points.fastWithinMinutes == 120);
  CHECK(rules.points.thrown == 5);
  CHECK(rules.points.fullBagBonus == 15);
  CHECK(rules.points.leftPenalty == 5);
  CHECK(rules.points.leftPenaltyCap == 20);
  REQUIRE(rules.levels.size() == 5);
  const std::vector<std::int32_t> from{0, 100, 300, 700, 1500};
  for (std::size_t level = 0; level < from.size(); ++level) {
    CHECK(rules.levels[level].from == from[level]);
  }
  CHECK(rules.levels[0].praisePercent == 0);
  CHECK(rules.levels[Master].bagSize == 10);
  CHECK(rules.levels[Master].title);
  CHECK(rules.levels[3].prize.gifts ==
        std::vector<GiftKind>{GiftKind::MissingCard, GiftKind::EvolutionItem});
  REQUIRE(rules.streaks.size() == 3);
  CHECK(rules.streaks[2].days == 14);
  CHECK(rules.praise.maps == std::vector<std::string>{"twna", "twnb", "room"});
}

TEST_CASE("every achievement has its reward in the pack's rules") {
  const CarerRules rules = packRules();
  for (const std::string_view id : TamerAchievements) {
    CHECK_MESSAGE(achievementReward(rules, id) != nullptr, id);
  }
  for (const std::string_view id : PartnerAchievements) {
    CHECK_MESSAGE(achievementReward(rules, id) != nullptr, id);
  }
  const Prize* first = achievementReward(rules, achievement::FirstScoop);
  REQUIRE(first != nullptr);
  CHECK(first->bits == 50);
  const Prize* tidy = achievementReward(rules, achievement::TidyDigimon);
  REQUIRE(tidy != nullptr);
  CHECK(tidy->happiness == 5);
  CHECK(tidy->bits == 0);
  CHECK(achievementReward(rules, "unknown") == nullptr);
}

TEST_CASE("poop_care rules refuse bad values") {
  const std::string text = packText();
  CHECK_FALSE(parsed(replaced(text, "bag_size: 5", "bag_size: 0")));
  CHECK_FALSE(parsed(replaced(text, "{id: novice, from: 0}", "{id: novice, from: 5}")));
  CHECK_FALSE(parsed(replaced(text, "from: 300", "from: 50")));
  CHECK_FALSE(parsed(replaced(text, "gifts: [rare_item]", "gifts: [money]")));
  CHECK_FALSE(parsed(replaced(text, "praise_percent: 25", "praise_percent: 150")));
  CHECK_FALSE(parsed(replaced(text, "{days: 7,", "{days: 2,")));
  CHECK_FALSE(parsed(replaced(text, "  clean_city: 10\n", "  clean_city: 10\n  extra: 1\n")));
  CHECK_FALSE(parsed(replaced(text, "first_scoop: {bits: 50}", "first_steps: {bits: 50}")));
  CHECK_FALSE(parsed(replaced(text, "first_scoop: {bits: 50}", "first_scoop: {bits: -5}")));
  CHECK_FALSE(parsed(replaced(text, ", maps: [twna, twnb, room]}", "}")));
}

TEST_CASE("a scoop gives its points and the fast bonus within two game hours") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  CHECK(scoopOwn(record, rules, 0, Now, Now + 120).points == 15);
  CHECK(scoopOwn(record, rules, 1, Now, Now + 121).points == 10);
  CHECK(scoop(record, rules, "twna01", 9, 9, Now, true).points == 10);
  CHECK(record.score == 35);
  CHECK(record.bag == 3);
  CHECK(record.piles.empty());
}

TEST_CASE("the bag holds five piles, then refuses; a bin empties it with points") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  fillBag(record, rules, 4);
  CHECK(record.bag == 4);
  CHECK(scoop(record, rules, "mayo01", 4, 1, Now, true).bagFull);
  const std::int32_t before = record.score;
  const Outcome full = scoop(record, rules, "mayo01", 5, 1, Now, true);
  CHECK(full.bagFull);
  CHECK(full.points == 0);
  CHECK(record.bag == 5);
  CHECK(record.score == before);

  const Outcome thrown = throwAway(record, rules, "mayo01_toilet", CityBins);
  CHECK(thrown.emptied == 5);
  CHECK(thrown.points == (5 * 5) + 15);
  CHECK(has(thrown.achievements, achievement::FullBag));
  CHECK(record.bag == 0);
  CHECK(throwAway(record, rules, "mayo01_toilet", CityBins).emptied == 0);

  fillBag(record, rules, 2);
  const Outcome partial = throwAway(record, rules, "mayo01_toilet", CityBins);
  CHECK(partial.points == 10);
  CHECK(partial.achievements.empty());
}

TEST_CASE("the master level upgrades the bag to ten") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  CHECK(bagCapacity(rules, record) == 5);
  record.score = 1500;
  GiftPool pool;
  const auto prizes = claimLevels(record, rules, pool);
  CHECK(prizes.size() == 4);
  CHECK(bagCapacity(rules, record) == 10);
  CHECK(hasTitle(rules, record));
  fillBag(record, rules, 9);
  CHECK(scoop(record, rules, "x", 0, 0, Now, true).bagFull);
  CHECK(record.bag == 10);
}

TEST_CASE("levels and their progress follow the score") {
  const CarerRules rules = packRules();
  CHECK(levelOf(rules, 0) == 0);
  CHECK(levelOf(rules, 99) == 0);
  CHECK(levelOf(rules, 100) == 1);
  CHECK(levelOf(rules, 699) == 2);
  CHECK(levelOf(rules, 700) == 3);
  CHECK(levelOf(rules, 99999) == 4);
  CHECK(levelProgress(rules, 50) == doctest::Approx(0.5));
  CHECK(levelProgress(rules, 200) == doctest::Approx(0.5));
  CHECK(levelProgress(rules, 2000) == doctest::Approx(1.0));
}

TEST_CASE("each level's prize is claimed once, even if the score drops and climbs back") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(7);
  record.score = 100;
  GiftPool pool{.missingCards = {3, 8}, .evolutionItems = {"fireball"}};
  auto prizes = claimLevels(record, rules, pool);
  REQUIRE(prizes.size() == 1);
  CHECK(prizes[0].level == Apprentice);
  CHECK(prizes[0].happiness == 5);
  REQUIRE(prizes[0].given.size() == 5);
  CHECK(prizes[0].given[0].card.has_value());
  CHECK(prizes[0].given[1].item == ItemCount{.item = "sup_recovery", .count = 2});
  CHECK(pool.missingCards.size() == 1);
  CHECK(claimLevels(record, rules, pool).empty());
  endDay(record, rules, 4);
  CHECK(record.score == 80);
  record.score = 120;
  CHECK(claimLevels(record, rules, pool).empty());
  record.score = 300;
  prizes = claimLevels(record, rules, pool);
  REQUIRE(prizes.size() == 1);
  CHECK(prizes[0].given[0].item == ItemCount{.item = "fireball"});
  CHECK(prizes[0].given[0].kind == GiftKind::EvolutionItem);
}

TEST_CASE("a gift falls back from a missing card to an evolution item to a rare item") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(3);
  GiftPool pool{.missingCards = {42}, .evolutionItems = {"mono_stone"}};
  auto card = drawGift(record, rules, pool, GiftKind::MissingCard);
  REQUIRE(card);
  CHECK(card->card == 42);
  auto evolution = drawGift(record, rules, pool, GiftKind::MissingCard);
  REQUIRE(evolution);
  CHECK(evolution->item == ItemCount{.item = "mono_stone"});
  auto rare = drawGift(record, rules, pool, GiftKind::EvolutionItem);
  REQUIRE(rare);
  CHECK(rare->kind == GiftKind::RareItem);
  CHECK(std::ranges::any_of(
      rules.rareItems, [&](const WeightedItem& item) { return item.item == rare->item->item; }));
}

TEST_CASE("the gifts are drawn from the record's own seeded sequence") {
  const CarerRules rules = packRules();
  const auto draws = [&](std::uint64_t seed) {
    CarerRecord record = newRecord(seed);
    GiftPool pool{.missingCards = {1, 2, 3, 4, 5, 6, 7, 8}, .evolutionItems = {}};
    std::vector<std::int32_t> cards;
    for (int draw = 0; draw < 5; ++draw) {
      cards.push_back(*drawGift(record, rules, pool, GiftKind::MissingCard)->card);
    }
    return cards;
  };
  CHECK(draws(11) == draws(11));
  CHECK(draws(11) != draws(12));
}

TEST_CASE("the day's end costs five a pile left, twenty at most, never below zero") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  record.score = 100;
  CHECK(endDay(record, rules, 1).points == -5);
  CHECK(endDay(record, rules, 3).points == -15);
  CHECK(endDay(record, rules, 9).points == -20);
  CHECK(record.score == 60);
  record.score = 7;
  CHECK(endDay(record, rules, 4).points == -7);
  CHECK(record.score == 0);
}

TEST_CASE("the scoop achievements unlock at one, ten, fifty and a hundred piles") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  std::vector<std::string> unlocked;
  for (std::int32_t pile = 0; pile < 100; ++pile) {
    const Outcome outcome = scoop(record, rules, "m", pile, 0, Now, true);
    for (const std::string& id : outcome.achievements) {
      unlocked.push_back(id + "@" + std::to_string(pile + 1));
    }
    record.bag = 0;
  }
  CHECK(unlocked ==
        std::vector<std::string>{"first_scoop@1", "hands_on@10", "sweeper@50", "cleanup_hero@100"});
}

TEST_CASE("the counted achievements report their progress toward the goal, capped at it") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  record.scooped = 37;
  record.cityThrows = 12;
  record.partner.cleanDays = 1;
  CHECK(achievementProgress(rules, record, achievement::HandsOn) ==
        AchievementProgress{.progress = 10, .goal = 10});
  CHECK(achievementProgress(rules, record, achievement::Sweeper) ==
        AchievementProgress{.progress = 37, .goal = 50});
  CHECK(achievementProgress(rules, record, achievement::Hero) ==
        AchievementProgress{.progress = 37, .goal = 100});
  CHECK(achievementProgress(rules, record, achievement::CleanCity) ==
        AchievementProgress{.progress = 10, .goal = 10});
  CHECK(achievementProgress(rules, record, achievement::TidyDigimon) ==
        AchievementProgress{.progress = 1, .goal = 3});
  CHECK_FALSE(achievementProgress(rules, record, achievement::AlwaysClean));
  record.partner.dropped = 4;
  record.partner.scooped = 3;
  CHECK(achievementProgress(rules, record, achievement::AlwaysClean) ==
        AchievementProgress{.progress = 3, .goal = 4});
  for (const std::string_view id : {achievement::FirstScoop, achievement::FullBag,
                                    achievement::SpotlessDay, achievement::GoodNeighbour}) {
    CHECK_FALSE(achievementProgress(rules, record, id));
  }
}

TEST_CASE("Buen vecino comes from another player's partner's pile") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  CHECK_FALSE(
      has(scoop(record, rules, "m", 0, 0, Now, true).achievements, achievement::GoodNeighbour));
  CHECK(has(scoop(record, rules, "m", 1, 0, Now, false).achievements, achievement::GoodNeighbour));
}

TEST_CASE("Ciudad limpia takes ten bags emptied into File City bins") {
  const CarerRules rules = packRules();
  CHECK(rules.achievements.cleanCity == 10);
  CarerRecord record = newRecord(1);
  for (std::int32_t bag = 1; bag < rules.achievements.cleanCity; ++bag) {
    fillBag(record, rules, 1);
    CHECK(throwAway(record, rules, CityBins[static_cast<std::size_t>(bag) % CityBins.size()],
                    CityBins)
              .achievements.empty());
    fillBag(record, rules, 1);
    CHECK(throwAway(record, rules, "trop02_toilet", CityBins).achievements.empty());
  }
  CHECK(throwAway(record, rules, CityBins.front(), CityBins).achievements.empty());
  CHECK(record.cityThrows == rules.achievements.cleanCity - 1);
  fillBag(record, rules, 1);
  CHECK(has(throwAway(record, rules, CityBins.front(), CityBins).achievements,
            achievement::CleanCity));
  fillBag(record, rules, 1);
  CHECK(throwAway(record, rules, CityBins.front(), CityBins).achievements.empty());
}

TEST_CASE("Día impecable, the streak prizes and Digimon pulcro come from clean days") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  record.wholeDay = false;
  CHECK(endDay(record, rules, 0).achievements.empty());
  const Outcome first = endDay(record, rules, 0);
  CHECK(has(first.achievements, achievement::SpotlessDay));
  CHECK_FALSE(first.streak);
  CHECK_FALSE(endDay(record, rules, 0).streak);
  const Outcome third = endDay(record, rules, 0);
  CHECK(third.streak == 3);
  CHECK(has(third.partnerAchievements, achievement::TidyDigimon));
  GiftPool pool;
  const auto prize = claimStreak(record, rules, third, pool);
  REQUIRE(prize);
  CHECK(prize->given.size() == 2);
  endDay(record, rules, 1);
  CHECK(record.cleanStreak == 0);
  for (int day = 1; day < 14; ++day) {
    CHECK_FALSE(endDay(record, rules, 0).streak == 14);
  }
  CHECK(endDay(record, rules, 0).streak == 14);
  CHECK(record.cleanStreak == 0);
  CHECK(endDay(record, rules, 0).achievements.empty());
}

TEST_CASE("Siempre limpio needs every pile of a life scooped; the life's awards become legacy") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(1);
  scoopOwn(record, rules, 0, Now, Now);
  scoopOwn(record, rules, 1, Now, Now);
  const Outcome clean = endLife(record, "agu");
  CHECK(has(clean.partnerAchievements, achievement::AlwaysClean));
  REQUIRE(record.legacy.size() == 1);
  CHECK(record.legacy[0] ==
        LegacyAward{.species = "agu", .life = 1, .achievement = "always_clean"});
  CHECK(record.partner.achievements.empty());
  CHECK(record.life == 2);

  noteDropped(record, {.map = "m", .x = 0, .y = 0, .dropped = Now});
  noteDropped(record, {.map = "m", .x = 1, .y = 0, .dropped = Now});
  record.bag = 0;
  scoop(record, rules, "m", 0, 0, Now, true);
  CHECK(endLife(record, "gabu").partnerAchievements.empty());
  CHECK(endLife(record, "biyo").partnerAchievements.empty());
}

TEST_CASE("forgetGone drops the own piles no longer on the ground") {
  CarerRecord record = newRecord(1);
  noteDropped(record, {.map = "m", .x = 0, .y = 0, .dropped = Now});
  noteDropped(record, {.map = "m", .x = 1, .y = 0, .dropped = Now});
  forgetGone(record, [](const OwnPile& pile) { return pile.x == 1; });
  REQUIRE(record.piles.size() == 1);
  CHECK(record.piles[0].x == 1);
}

TEST_CASE("nobody praises a novice; a resident speaks once a day") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(5);
  for (std::int32_t resident = 0; resident < 50; ++resident) {
    CHECK_FALSE(meetResident(record, rules, resident, 1));
  }
  // Met as a novice, a resident may still speak that day once the player levels up.
  CHECK(record.praise.spoken.empty());
  record.score = 1500;
  record.praise = {};
  bool spoke = false;
  std::int32_t met = 0;
  for (; met < 20 && !spoke; ++met) {
    spoke = meetResident(record, rules, met, 2).has_value();
  }
  CHECK(spoke);
  for (std::int32_t resident = 0; resident < met; ++resident) {
    CHECK_FALSE(meetResident(record, rules, resident, 2));
  }
}

TEST_CASE("the praise chance grows with the level") {
  const CarerRules rules = packRules();
  const auto praises = [&](std::int32_t score) {
    CarerRecord record = newRecord(9);
    record.score = score;
    std::int32_t spoke = 0;
    for (std::int64_t day = 0; day < 400; ++day) {
      spoke += meetResident(record, rules, 1, day) ? 1 : 0;
    }
    return spoke;
  };
  const std::int32_t apprentice = praises(100);
  const std::int32_t expert = praises(700);
  const std::int32_t master = praises(1500);
  CHECK(apprentice > 60);
  CHECK(apprentice < 140);
  CHECK(expert > apprentice);
  CHECK(master > expert);
}

TEST_CASE("at most one gift per resident and two in all on a game day") {
  const CarerRules rules = packRules();
  CarerRecord record = newRecord(2);
  record.score = 1500;
  for (std::int64_t day = 0; day < 200; ++day) {
    std::int32_t gifts = 0;
    for (std::int32_t resident = 0; resident < 30; ++resident) {
      for (int again = 0; again < 3; ++again) {
        const auto praise = meetResident(record, rules, resident, day);
        const bool gave = praise && praise->gift;
        gifts += gave ? 1 : 0;
        CHECK((!gave || again == 0));
      }
    }
    CHECK(gifts <= 2);
  }
}
