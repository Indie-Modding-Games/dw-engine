#include <GameSession.hpp>
#include <ResidentChallenges.hpp>

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>

#include "PackStoryRig.hpp"

using dwe::session::challengeStat;
using dwe::session::testing::loadedRig;
using dwe::session::testing::packStoryDigimon;
using dwe::session::testing::packStoryRig;
using dwe::session::testing::runPackStory;
using dwe::session::testing::savedFile;
using dwe::session::testing::TestPacks;

namespace {

constexpr std::string_view Challenges = R"(rule:
  partner_percent: 25
  stages: same_or_lower
pools:
  - {id: original}
  - {id: new, needs_all_recruited: true}
residents:
  - {id: rook, species: rook, pool: original, reward: {bits: 300}}
  - {id: champ, species: champ, pool: original}
  - {id: pebble, species: "more:pebble", pool: new}
)";

// A game past the ending with the rookie resident recruited, on the first day after.
dwe::session::testing::PackStoryRig clearedDay(const TestPacks& packs) {
  auto game = packStoryRig(packs);
  REQUIRE(game.city->setRecruited("rook", true).has_value());
  game.session->progress().markGameCleared(std::nullopt);
  game.challenges->newDay(*game.session);
  return game;
}

} // namespace

TEST_CASE("a challenger's stats keep up with the partner's, at most 9999") {
  CHECK(challengeStat(500, 200, 25) == 500);
  CHECK(challengeStat(100, 800, 25) == 1000);
  CHECK(challengeStat(100, 9000, 25) == 9999);
  CHECK_FALSE(
      dwe::session::parseResidentChallenges("rule: {partner_percent: 0, stages: any}\npools: []\n"
                                            "residents: [{id: a, species: b, pool: nowhere}]\n")
          .has_value());
}

TEST_CASE("after the ending each open pool sends a recruited resident of the partner's stage") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon},
                        {"data/resident_challenges.yaml", Challenges}};
  const auto game = packStoryRig(packs);
  REQUIRE(game.city->setRecruited("rook", true).has_value());
  REQUIRE(game.city->setRecruited("champ", true).has_value());
  game.challenges->newDay(*game.session);
  CHECK_FALSE(game.challenges->challenger("original").has_value());

  game.session->progress().markGameCleared(std::nullopt);
  game.challenges->newDay(*game.session);
  // The champion is above the rookie partner; the new pool waits for all its residents.
  CHECK(game.challenges->challenger("original") == std::string{"rook"});
  CHECK_FALSE(game.challenges->challenger("new").has_value());
  runPackStory(game, "assert(story.challenger('original') == 'rook')\n"
                     "assert(story.challenger('new') == nil)");

  dwe::session::BattleRequest request;
  dwe::game::battle::Combatant rook;
  rook.species = "rook";
  rook.stats = {.maxHp = 50, .maxMp = 50, .offense = 1, .defense = 1, .speed = 1, .brain = 1};
  request.enemies.push_back(rook);
  runPackStory(game, "story.arm_challenge('original')");
  game.challenges->adjustBattle(*game.session, request);
  const auto& partner = game.session->partner().state().stats.base;
  CHECK(request.enemies[0].stats.maxHp ==
        challengeStat(50, partner[dwe::game::partner::Stat::Hp], 25));
  CHECK(request.enemies[0].hp == request.enemies[0].stats.maxHp);
  CHECK_FALSE(request.noItems);

  runPackStory(game, "story.lose_challenge('original')\n"
                     "assert(story.challenger('original') == 'rook')\n"
                     "story.win_challenge('original')\n"
                     "assert(story.challenger('original') == nil)\n"
                     "assert(not pcall(story.win_challenge, 'original'))");

  // Never the one of the day before, so the only rookie stays home a day.
  game.challenges->newDay(*game.session);
  CHECK_FALSE(game.challenges->challenger("original").has_value());
  REQUIRE(game.city->setRecruited("more:pebble", true).has_value());
  game.challenges->newDay(*game.session);
  CHECK(game.challenges->challenger("original") == std::string{"rook"});
  CHECK(game.challenges->challenger("new") == std::string{"pebble"});

  const auto loaded = loadedRig(packs, savedFile(game));
  CHECK(loaded.challenges->challenger("new") == std::string{"pebble"});
}

TEST_CASE("without the table there are no challenges") {
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon}};
  const auto game = clearedDay(packs);
  CHECK_FALSE(game.challenges->challenger("original").has_value());
}

TEST_CASE("a no_items rule keeps the bag shut in the challenger's fight only") {
  const auto table = dwe::session::parseResidentChallenges(
      "rule: {partner_percent: 0, stages: any, no_items: true}\npools: [{id: p}]\n"
      "residents: [{id: rook, species: rook, pool: p}]\n");
  REQUIRE(table.has_value());
  CHECK(table->noItems);
  CHECK_FALSE(dwe::session::parseResidentChallenges(Challenges)->noItems);

  std::string strict{Challenges};
  strict.insert(strict.find("pools:"), "  no_items: true\n");
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon},
                        {"data/resident_challenges.yaml", strict}};
  const auto game = clearedDay(packs);

  dwe::session::BattleRequest wild;
  game.challenges->adjustBattle(*game.session, wild);
  CHECK_FALSE(wild.noItems);

  dwe::session::BattleRequest request;
  dwe::game::battle::Combatant rook;
  rook.species = "rook";
  request.enemies.push_back(rook);
  runPackStory(game, "story.arm_challenge('original')");
  game.challenges->adjustBattle(*game.session, request);
  CHECK(request.noItems);
}

TEST_CASE("a challenger's riddle of the day must be answered before the fight") {
  CHECK_FALSE(dwe::session::parseResidentChallenges(
                  "rule: {partner_percent: 0, stages: any}\npools: [{id: p}]\n"
                  "residents: [{id: rook, species: rook, pool: p, riddles: [nope]}]\n")
                  .has_value());
  CHECK_FALSE(dwe::session::parseResidentChallenges(
                  "rule: {partner_percent: 0, stages: any}\npools: [{id: p}]\nresidents: []\n"
                  "riddles: [{id: r, prompt: q, answers: [a, b], correct: 3}]\n")
                  .has_value());

  std::string riddled{Challenges};
  riddled.replace(riddled.find("reward: {bits: 300}"),
                  std::string_view{"reward: {bits: 300}"}.size(),
                  "reward: {bits: 300}, riddles: [moon]");
  riddled += "riddles:\n  - {id: moon, prompt: riddle.moon, answers: [riddle.sun, riddle.moon_a], "
             "correct: 2}\n";
  const TestPacks packs{{"data/digimon.yaml", packStoryDigimon},
                        {"data/resident_challenges.yaml", riddled}};
  const auto game = clearedDay(packs);
  REQUIRE(game.challenges->riddle("original") != nullptr);
  runPackStory(game, "assert(story.challenge_riddle('original') == 'riddle.moon')\n"
                     "assert(story.riddle_answer('original', 1) == 'riddle.sun')\n"
                     "assert(story.riddle_answer('original', 3) == nil)\n"
                     "assert(not pcall(story.arm_challenge, 'original'))\n"
                     "assert(story.solve_riddle('original', 1) == false)");

  const auto unanswered = loadedRig(packs, savedFile(game));
  CHECK(unanswered.challenges->riddle("original") != nullptr);

  runPackStory(game, "assert(story.solve_riddle('original', 2) == true)\n"
                     "assert(story.challenge_riddle('original') == nil)\n"
                     "story.arm_challenge('original')");
  const auto answered = loadedRig(packs, savedFile(game));
  CHECK(answered.challenges->riddle("original") == nullptr);
  CHECK(answered.challenges->arm("original").has_value());

  // A save from before riddles has no riddle of the day, so its fight can be armed.
  const TestPacks plainPacks{{"data/digimon.yaml", packStoryDigimon},
                             {"data/resident_challenges.yaml", Challenges}};
  const auto plain = clearedDay(plainPacks);
  const auto old = loadedRig(packs, savedFile(plain));
  CHECK(old.challenges->riddle("original") == nullptr);
  CHECK(old.challenges->arm("original").has_value());
}
