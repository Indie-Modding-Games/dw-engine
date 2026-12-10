#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "folder/BattleFormulas.hpp"
#include "folder_kit.hpp"

using namespace folder_test;

TEST_CASE("a folder battle's strip gives orders and stances") {
  Battle battle = startBattle(folderDuel(evenStats(300, 100), evenStats(300, 100)), 1);
  CHECK(battle.system() == BattleSystemId::Folder);
  REQUIRE(battle.folderOf(PartnerId) != nullptr);
  CHECK(battle.defenseBarCapacity(PartnerId) == 600);
  const CommandState& commands = battle.state().commands;
  CHECK(commands.menu == std::vector<Command>{Command::Finisher, Command::Flee, Command::Change,
                                              Command::Defend, Command::Distance, Command::Moderate,
                                              Command::Attack, Command::Technique2,
                                              Command::Technique1, Command::YourCall});
  CHECK(commands.current == Command::Attack);
  REQUIRE(battle.command(Command::Defend));
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Guard);
  CHECK(battle.state().commands.current == Command::Defend);
  REQUIRE(battle.command(Command::Technique2));
  REQUIRE(battle.folderOf(PartnerId)->queue.size() == 1);
  CHECK(battle.folderOf(PartnerId)->queue[0].slot == 1);
  REQUIRE(battle.command(Command::YourCall));
  CHECK(battle.folderOf(PartnerId)->queue.empty());
  CHECK_FALSE(battle.command(Command::Finisher));
  CHECK(battle.order(0, 1));
  CHECK_FALSE(battle.order(2, 1));
  CHECK_FALSE(battle.order(0, PartnerId + 7));
  CHECK(battle.command(Command::Flee));
}

// The fourth technique (BattleCombatant.hpp): the strip carries it when the fighter equips one,
// and its order picks the fourth equipped move.
TEST_CASE("a fighter with a fourth technique gets a fourth command on the strip") {
  Battle battle = startBattle(folderDuel(evenStats(300, 100), evenStats(300, 100),
                                         {"punch", "shot", "dizzy_ray", "poison_bite"}),
                              1);
  const CommandState& commands = battle.state().commands;
  CHECK(std::ranges::find(commands.menu, Command::Technique4) != commands.menu.end());
  REQUIRE(battle.command(Command::Technique4));
  REQUIRE(battle.folderOf(PartnerId)->queue.size() == 1);
  CHECK(battle.folderOf(PartnerId)->queue[0].slot == 3);
  // The finisher is none of the four: it stands outside the techniques' commands.
  CHECK_FALSE(battle.command(Command::Finisher));
}

// A technique ordered from Guard drops the guard, and the stance delay prices a change
// (folder-battle.md §6).
TEST_CASE("a technique ordered from Guard drops the guard, and the stance delay prices a change") {
  BattleSetup setup = folderDuel(evenStats(300, 100), evenStats(300, 100));
  setup.startStance = Stance::Guard;
  Battle battle = startBattle(std::move(setup), 1);
  REQUIRE(battle.folderOf(PartnerId)->stance == Stance::Guard);
  // A ranged technique holds its ground; the delay starts and a command during it does not take.
  REQUIRE(battle.command(Command::Technique2));
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Hold);
  const std::int32_t delay = battle.folderOf(PartnerId)->stanceDelayFrames;
  CHECK(delay == folder::stanceDelayFrames(folderRules(), 100));
  CHECK(battle.folderOf(PartnerId)->stanceDelayLength == delay);
  REQUIRE(battle.command(Command::Defend));
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Hold);
  CHECK(battle.folderOf(PartnerId)->stanceDelayFrames == delay);
  // The delay runs out and the next command applies.
  runFrames(battle, delay);
  CHECK(battle.folderOf(PartnerId)->stanceDelayFrames == 0);
  REQUIRE(battle.command(Command::Defend));
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Guard);
  // A technique ordered while the delay runs still drops the guard, and restarts the delay.
  REQUIRE(battle.command(Command::Technique1));
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Aggressive);
  CHECK(battle.folderOf(PartnerId)->stanceDelayFrames ==
        folder::stanceDelayFrames(folderRules(), 100));
  // The same stance again neither applies nor restarts the delay.
  const std::int32_t left = battle.folderOf(PartnerId)->stanceDelayFrames;
  runFrames(battle, left / 2);
  REQUIRE(battle.command(Command::Attack));
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Aggressive);
  CHECK(battle.folderOf(PartnerId)->stanceDelayFrames == left - left / 2);
}

TEST_CASE("each strip order keeps the foe Change picked when it was given") {
  BattleSetup setup = folderDuel(evenStats(300, 100), evenStats(300, 100));
  setup.enemies.push_back(fighterWith("foe2", evenStats(300, 100), {"punch"}, {.x = 600, .z = 0}));
  Battle battle = startBattle(std::move(setup), 1);
  REQUIRE(battle.state().fighters[PartnerId].target == FighterId{1});
  REQUIRE(battle.command(Command::Change));
  REQUIRE(battle.state().fighters[PartnerId].target == FighterId{2});
  REQUIRE(battle.command(Command::Technique1));
  REQUIRE(battle.command(Command::Change));
  REQUIRE(battle.command(Command::Technique2));
  const std::vector<Order>& queue = battle.folderOf(PartnerId)->queue;
  REQUIRE(queue.size() == 2);
  CHECK(queue[0].target == FighterId{2});
  CHECK(queue[1].target == FighterId{1});
}
