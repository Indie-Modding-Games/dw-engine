#include <ScreenHistory.hpp>
#include <StoryBattle.hpp>
#include <StoryPorts.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "StoryTestPorts.hpp"

using namespace dwe::game::story;

namespace {

// The original ruleset's numbers (rules/original/story_scenes.yaml).
constexpr std::int64_t Predefined = 250;
constexpr std::int64_t FirstEnemy = 251;
constexpr std::int64_t NoEnemy = 255;
constexpr std::int64_t FixedFight = 1;
constexpr std::int64_t Tamerless = 2;
constexpr StoryBattleRules Rules{.outcomeVariable = 255,
                                 .predefinedVariable = Predefined,
                                 .firstEnemyVariable = FirstEnemy,
                                 .enemyCount = 3,
                                 .noEnemy = NoEnemy,
                                 .defeatSection = 0x4de,
                                 .counterMax = 9999,
                                 .fixedFightTrigger = FixedFight,
                                 .tamerlessTrigger = Tamerless,
                                 .showNameVariable = 6,
                                 .showNameNever = 2};

using BattleFakeState = dwe::game::story::tests::SizedStoryState;

// A map whose NPCs have the script ids `entities` names; the player was touched by `touchedBy`.
class FakeBattle final : public StoryBattlePort {
public:
  FakeBattle(std::map<std::int64_t, std::int64_t> entities, std::optional<std::int64_t> touchedBy)
      : entities_{std::move(entities)}, touchedBy_{touchedBy} {}

  [[nodiscard]] std::optional<std::int64_t> entityOf(std::int64_t scriptId) const override {
    const auto found = entities_.find(scriptId);
    return found == entities_.end() ? std::nullopt : std::optional{found->second};
  }
  [[nodiscard]] std::optional<std::int64_t> fighterOf(std::int64_t scriptId) override {
    if (const auto gone = offMap.extract(scriptId)) {
      entities_.emplace(gone.key(), gone.mapped());
    }
    return entityOf(scriptId);
  }
  [[nodiscard]] std::optional<std::int64_t> talkedTo() const override { return touchedBy_; }
  [[nodiscard]] std::optional<std::int64_t> sectionOwner() const override { return owner; }
  void startBattle(const ScriptedBattle& battle) override { started = battle; }
  std::optional<BattleOutcome> battleOutcome() override { return std::exchange(outcome, {}); }
  void startCameraReturn() override {
    ++cameraReturns;
    cameraMoving = true;
  }
  [[nodiscard]] bool cameraReturned() const override { return !cameraMoving; }
  void holdAfterFixedFight() override {}

  // The NPCs an earlier battle sent off the map, which come back to fight.
  std::map<std::int64_t, std::int64_t> offMap;
  std::optional<ScriptedBattle> started;
  // The NPC whose section runs, when the story says so.
  std::optional<std::int64_t> owner;
  // The outcome the next poll reads, and the camera's pans back onto the player.
  std::optional<BattleOutcome> outcome;
  int cameraReturns = 0;
  bool cameraMoving = false;

private:
  std::map<std::int64_t, std::int64_t> entities_;
  std::optional<std::int64_t> touchedBy_;
};

// The bridge of the forest: NPCs with script ids 5, 6 and 7 at entities 2, 3 and 4; the one with
// script id 7 touched the player and its section asks for a battle with none predefined.
FakeBattle bridge() {
  return FakeBattle{{{5, 2}, {6, 3}, {7, 4}}, 7};
}

// The player came from map 3 into map 5.
ScreenHistory walkedIntoMap5() {
  ScreenHistory screens;
  screens.start(3, 0);
  screens.enter(5, 2);
  return screens;
}

// A section whose outcome variable is at 1, the player just walked into map 5 and the battle asked
// for started.
struct StartedBattle {
  StartedBattle() {
    REQUIRE(state.setVariable(Rules.outcomeVariable, 1));
    task = battles.startBattle();
    REQUIRE(task.has_value());
  }

  BattleFakeState state;
  FakeBattle battle = bridge();
  ScreenHistory screens = walkedIntoMap5();
  StoryBattles battles{state, battle, screens, Rules};
  decltype(std::declval<StoryBattles&>().startBattle()) task;
};

// The setup a section leaves for its predefined battle with the NPC of script id `enemy`, a fight
// with no flight.
void predefine(BattleFakeState& state, std::int64_t enemy) {
  REQUIRE(state.setVariable(Predefined, 1));
  REQUIRE(state.setVariable(FirstEnemy, enemy));
  REQUIRE(state.setVariable(FirstEnemy + 1, NoEnemy));
  REQUIRE(state.setVariable(FirstEnemy + 2, NoEnemy));
  REQUIRE(state.setTrigger(FixedFight, true));
}

// The section of the NPC of script id `enemy` started its predefined battle among those of the
// bridge, or among those of `entities` with the ones of `offMap` sent away.
struct PredefinedBattle {
  explicit PredefinedBattle(std::int64_t enemy) : battle(bridge()) { start(enemy); }
  PredefinedBattle(std::int64_t enemy, std::map<std::int64_t, std::int64_t> entities,
                   std::map<std::int64_t, std::int64_t> offMap)
      : battle{std::move(entities), std::nullopt} {
    battle.offMap = std::move(offMap);
    start(enemy);
  }

  void start(std::int64_t enemy) {
    predefine(state, enemy);
    task = battles.startBattle();
    REQUIRE(task.has_value());
  }

  void checkSetupDropped() const {
    CHECK_FALSE(state.trigger(FixedFight).value_or(true));
    CHECK_FALSE(state.trigger(Tamerless).value_or(true));
    CHECK(state.variable(Predefined).value_or(-1) == 0);
  }

  BattleFakeState state;
  FakeBattle battle;
  ScreenHistory screens = walkedIntoMap5();
  StoryBattles battles{state, battle, screens, Rules};
  decltype(std::declval<StoryBattles&>().startBattle()) task;
};

// The battle the story started fights the NPC at `entity`, with a flight allowed.
void checkFights(const FakeBattle& battle, std::int64_t entity) {
  REQUIRE(battle.started.has_value());
  CHECK(battle.started->enemies == std::vector<std::int64_t>{entity});
  CHECK(battle.started->joinable);
}

} // namespace

TEST_CASE("a battle with none predefined fights the NPC that touched the player") {
  BattleFakeState state;
  FakeBattle battle = bridge();
  ScreenHistory screens;
  StoryBattles battles{state, battle, screens, Rules};
  REQUIRE(battles.startBattle().has_value());
  checkFights(battle, 4);
  CHECK_FALSE(battle.started->fixedFight);
  CHECK_FALSE(battle.started->predefined);
}

TEST_CASE("a predefined battle fights the NPCs its variables name, turned into entities") {
  const PredefinedBattle story{6};
  REQUIRE(story.battle.started.has_value());
  CHECK(story.battle.started->enemies == std::vector<std::int64_t>{3});
  CHECK_FALSE(story.battle.started->joinable);
  CHECK(story.battle.started->fixedFight);
  CHECK(story.state.variable(FirstEnemy).value_or(-1) == 3);
  CHECK(story.state.variable(Predefined).value_or(-1) == 1);
  // btl.c: loadBattleData plays the event battle theme for it (IS_PREDEFINED_BATTLE).
  CHECK(story.battle.started->predefined);
}

TEST_CASE(
    "a predefined setup a fled fight left behind does not keep the next battle from starting") {
  // A fight fled before Run was taken off fixed fights skipped the end of its section: trigger 1,
  // variable 250 at 1 and its enemy turned into entity 3 in variable 251, on another map. The next
  // NPC that touches the player found no enemy, the story read a victory and the NPC's section ran
  // again forever.
  BattleFakeState state;
  predefine(state, 3);
  FakeBattle battle = bridge();
  ScreenHistory screens;
  StoryBattles battles{state, battle, screens, Rules};
  REQUIRE(battles.startBattle().has_value());
  REQUIRE(battle.started.has_value());
  CHECK(battle.started->enemies == std::vector<std::int64_t>{4});
  CHECK(battle.started->joinable);
  CHECK_FALSE(battle.started->predefined);
  CHECK(state.variable(Predefined).value_or(-1) == 0);
}

TEST_CASE("a predefined enemy an earlier battle sent off the map comes back to fight (#576)") {
  const PredefinedBattle story{9, {{5, 2}}, {{9, 6}}};
  REQUIRE(story.battle.started.has_value());
  CHECK(story.battle.started->enemies == std::vector<std::int64_t>{6});
  CHECK(story.battle.started->fixedFight);
  CHECK(story.battle.started->predefined);
}

TEST_CASE("a story battle whose section does not go on leaves no fixed fight behind (#576)") {
  // The section puts trigger 1 and variable 250 back after its battle; when it never gets there,
  // the next wild battle would allow no flight and look for the story's enemies.
  for (const BattleOutcome outcome : {BattleOutcome::Refused, BattleOutcome::NotStarted,
                                      BattleOutcome::Fled, BattleOutcome::Defeat}) {
    CAPTURE(static_cast<int>(outcome));
    PredefinedBattle story{6};
    story.battle.outcome = outcome;
    static_cast<void>((*story.task)->tick());
    story.checkSetupDropped();
  }

  const PredefinedBattle nobody{9, {{5, 2}}, {}};
  CHECK_FALSE(nobody.battle.started.has_value());
  nobody.checkSetupDropped();
}

TEST_CASE("trigger 2 asks for a battle the partner fights alone") {
  const PredefinedBattle usual{6};
  REQUIRE(usual.battle.started.has_value());
  CHECK_FALSE(usual.battle.started->tamerless);

  BattleFakeState state;
  predefine(state, 6);
  REQUIRE(state.setTrigger(Tamerless, true));
  FakeBattle battle = bridge();
  ScreenHistory screens;
  StoryBattles battles{state, battle, screens, Rules};
  const auto task = battles.startBattle();
  REQUIRE(task.has_value());
  REQUIRE(battle.started.has_value());
  CHECK(battle.started->tamerless);
  battle.outcome = BattleOutcome::Defeat;
  static_cast<void>((*task)->tick());
  CHECK_FALSE(state.trigger(Tamerless).value_or(true));
}

TEST_CASE("a victory goes on once the camera has panned back onto the player") {
  // script_interp.c:1949: after a won battle the camera's slot pans to the player (0xFD) in 10
  // frames and the section waits on it; the player ran back in the battle's opening and would stay
  // off the centre of the screen.
  BattleFakeState state;
  FakeBattle battle = bridge();
  ScreenHistory screens;
  StoryBattles battles{state, battle, screens, Rules};
  const auto task = battles.startBattle();
  REQUIRE(task.has_value());
  CHECK(std::holds_alternative<TaskRunning>((*task)->tick()));
  CHECK(battle.cameraReturns == 0);
  battle.outcome = BattleOutcome::Victory;
  CHECK(std::holds_alternative<TaskRunning>((*task)->tick()));
  CHECK(battle.cameraReturns == 1);
  CHECK(std::holds_alternative<TaskRunning>((*task)->tick()));
  battle.cameraMoving = false;
  CHECK(std::holds_alternative<TaskDone>((*task)->tick()));
  CHECK(battle.cameraReturns == 1);
}

TEST_CASE("a fixed fight won leaves the camera where it is") {
  // script_interp.c:1944: with trigger 1 set the section goes on at once, with no pan.
  BattleFakeState state;
  FakeBattle battle = bridge();
  ScreenHistory screens;
  StoryBattles battles{state, battle, screens, Rules};
  const auto task = battles.startBattle();
  REQUIRE(task.has_value());
  REQUIRE(state.setTrigger(FixedFight, true));
  battle.outcome = BattleOutcome::Victory;
  CHECK(std::holds_alternative<TaskDone>((*task)->tick()));
  CHECK(battle.cameraReturns == 0);
}

TEST_CASE("a battle that cannot start is taken as a flight, never as a win") {
  // Before, the game reported a victory when it could not start a story battle (no enemy on the
  // map, a species missing from the content), and the section went on as if the fight was won.
  StartedBattle fight;
  auto& [state, battle, screens, battles, task] = fight;
  battle.outcome = BattleOutcome::NotStarted;
  const TaskStep step = (*task)->tick();
  const auto* back = std::get_if<TaskMapChange>(&step);
  REQUIRE(back != nullptr);
  CHECK(back->change.map == 3);
  CHECK(state.variable(Rules.outcomeVariable).value_or(-1) == 0);
  CHECK(battle.cameraReturns == 0);
  // A flight the player never took is not counted.
  CHECK(battles.counters().fled == 0);
}

TEST_CASE("a battle the shared world refuses ends the section where it stands, with no flight") {
  // Co-op holds its battles while one runs or a partner dies: the refusal used to run the flight
  // and send the group back to the previous screen on every touch.
  StartedBattle fight;
  auto& [state, battle, screens, battles, task] = fight;
  battle.outcome = BattleOutcome::Refused;
  CHECK(std::holds_alternative<TaskEnded>((*task)->tick()));
  CHECK(screens.place().screen == 5);
  CHECK(screens.place().previousScreen == 3);
  CHECK(state.variable(Rules.outcomeVariable).value_or(-1) == 1);
  CHECK(state.variable(Rules.showNameVariable).value_or(-1) != Rules.showNameNever);
  CHECK(battle.cameraReturns == 0);
  CHECK(battles.counters().fled == 0);

  // The NPC can start it again, and this time it is fought.
  const auto again = battles.startBattle();
  REQUIRE(again.has_value());
  battle.outcome = BattleOutcome::Victory;
  CHECK(std::holds_alternative<TaskRunning>((*again)->tick()));
}

TEST_CASE("a battle with nobody known as talked to fights the NPC whose section starts it") {
  // The contact that names the NPC talked to can be gone by the time start_battle runs; the
  // section's own NPC is the enemy, as the opening fights need.
  BattleFakeState state;
  FakeBattle battle{{{5, 2}, {6, 3}, {7, 4}}, std::nullopt};
  battle.owner = 7;
  ScreenHistory screens;
  StoryBattles battles{state, battle, screens, Rules};
  REQUIRE(battles.startBattle().has_value());
  checkFights(battle, 4);
}

TEST_CASE("a battle with no enemy to name ends its section, never a flight") {
  BattleFakeState state;
  FakeBattle battle{{{5, 2}, {6, 3}, {7, 4}}, std::nullopt};
  ScreenHistory screens = walkedIntoMap5();
  StoryBattles battles{state, battle, screens, Rules};
  const auto task = battles.startBattle();
  REQUIRE(task.has_value());
  CHECK_FALSE(battle.started.has_value());
  CHECK(std::holds_alternative<TaskEnded>((*task)->tick()));
  CHECK(screens.place().screen == 5);
  CHECK(battles.counters().fled == 0);
}
