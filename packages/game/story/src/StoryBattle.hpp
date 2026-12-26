#pragma once

#include <CoreError.hpp>
#include <ScreenHistory.hpp>
#include <StoryPorts.hpp>
#include <StoryTask.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// start_battle: the story's battles and what their outcome does to the script (script_interp.c:
// scriptInstruction64to7E, SCRIPT_OP_START_BATTLE; tamer.c: startBattle). The battle itself and
// what it does to the partner and the bag are the battle system's; the story starts it through a
// port and reads its outcome.
namespace dwe::game::story {

// The original's outcome, as start_battle writes it into a variable: -1, 0 or 1. NotStarted is
// dwe's own: the battle could not start (no enemy on the map, a species missing from the content);
// the story takes it as a flight, never as a win, and logs it as an error. Refused is co-op's: the
// shared world holds its battles (one runs, a partner dies); the section ends where it stands, with
// no flight, so the NPC can start it again.
enum class BattleOutcome : std::int8_t {
  Defeat = -1,
  Fled = 0,
  Victory = 1,
  NotStarted = 2,
  Refused = 3
};

// The numbers of the scripted battle, from the ruleset.
struct StoryBattleRules {
  // The variable that gets the outcome, as a byte (-1 is 255).
  std::int64_t outcomeVariable = 0;
  // While this variable is not 0 the enemies are the ones in the variables from firstEnemy on
  // (enemyCount of them), each a script id or noEnemy; start_battle turns them into entities.
  std::int64_t predefinedVariable = 0;
  std::int64_t firstEnemyVariable = 0;
  std::int64_t enemyCount = 0;
  std::int64_t noEnemy = 0;
  // A lost battle moves the script to this section of the map-head script.
  std::uint16_t defeatSection = 0;
  // The counters of battles started and fled stop here.
  std::int64_t counterMax = 0;
  // While this trigger is set the fight cannot be fled and the camera does not pan back onto the
  // player after a victory.
  std::int64_t fixedFightTrigger = 0;
  // While this trigger is set only the partner fights: no commands and no bag.
  std::int64_t tamerlessTrigger = 0;
  // A fled battle's map change shows no name: the runner's show-name variable is set to never.
  std::int64_t showNameVariable = 0;
  std::int64_t showNameNever = 0;
};

// What the battle needs from the field and the battle system.
struct ScriptedBattle {
  // The entities the predefined enemies are, in order; empty: the one that started the script and
  // those that join it (btl.c: handleBattleStart).
  std::vector<std::int64_t> enemies;
  // The fight cannot be fled (btl.c: handleBattleStart, FLEE_DISABLED).
  bool fixedFight = false;
  // The partner fights alone, without commands or items (battle_setup.c: IS_TAMERLESS_BATTLE).
  bool tamerless = false;
  // No predefined enemies: the other NPCs on screen may join the touched one (btl.c:
  // handleBattleStart rolls them by the flee table).
  bool joinable = false;
  // The script named the enemies (IS_PREDEFINED_BATTLE): btl.c: loadBattleData plays the event
  // battle theme for it.
  bool predefined = false;
};

class StoryBattlePort {
public:
  StoryBattlePort() = default;
  StoryBattlePort(const StoryBattlePort&) = delete;
  StoryBattlePort& operator=(const StoryBattlePort&) = delete;
  StoryBattlePort(StoryBattlePort&&) = delete;
  StoryBattlePort& operator=(StoryBattlePort&&) = delete;
  virtual ~StoryBattlePort() = default;

  // The entity a script id names: 0xFD the player, 0xFC the partner, an NPC by its script id;
  // nothing when no entity has it (script_value.c: scriptIdToEntityId).
  [[nodiscard]] virtual std::optional<std::int64_t> entityOf(std::int64_t scriptId) const = 0;
  // The same for an enemy the story picked: it fights wherever a battle left it, so one that was
  // sent off the map comes back to it (btl.c: handleBattleStart).
  [[nodiscard]] virtual std::optional<std::int64_t> fighterOf(std::int64_t scriptId) {
    return entityOf(scriptId);
  }
  // The script id of the NPC the player last talked to or was touched by: the enemy of a battle
  // with none predefined (script_interp.c: callScriptSection keeps TALKED_TO_ENTITY, which
  // tamer.c: startBattle hands to btl.c: handleBattleStart); nothing when there is none.
  [[nodiscard]] virtual std::optional<std::int64_t> talkedTo() const { return std::nullopt; }
  // That NPC's entity itself, which can differ from entityOf(talkedTo()) when several NPCs share
  // its script id (a map's wild NPCs of one species); nothing when it is not known.
  [[nodiscard]] virtual std::optional<std::int64_t> talkedEntity() const { return std::nullopt; }
  // The id of the section the battle's script runs in, which for an NPC's section is that NPC's
  // script id (tamer.c: callScriptSection(npc.scriptId)): the enemy when nothing says who the
  // player talked to; nothing when no section runs.
  [[nodiscard]] virtual std::optional<std::int64_t> sectionOwner() const { return std::nullopt; }
  virtual void startBattle(const ScriptedBattle& battle) = 0;
  // The outcome once the battle and its aftermath are over; nothing while it runs.
  virtual std::optional<BattleOutcome> battleOutcome() = 0;
  // After a victory the camera pans back onto the player in 10 frames and the script waits for it
  // (script_interp.c:1949: SCRIPT_MOVEMENT[10], the camera's slot, type 7 to entity 0xFD at speed
  // 10, WAIT_FOR_ENTITY 10; map.c: tickCameraMoveToEntity): the player ran back in the battle's
  // opening, and the field follows on centred on it.
  virtual void startCameraReturn() = 0;
  [[nodiscard]] virtual bool cameraReturned() const = 0;
  // A fixed fight won: every character on the map stays where it is (script_interp.c:1944,
  // setMovementEnabled(-1, 1)).
  virtual void holdAfterFixedFight() = 0;
};

// The battles the story counted (BATTLES_STARTED, BATTLES_FLED), for the medals.
struct BattleCounters {
  std::int64_t started = 0;
  std::int64_t fled = 0;

  friend bool operator==(const BattleCounters&, const BattleCounters&) = default;
};

class StoryBattles {
public:
  // The ports and the history must outlive the battles and the tasks they start.
  StoryBattles(StoryStatePort& state, StoryBattlePort& battle, ScreenHistory& screens,
               StoryBattleRules rules);

  // start_battle: counts it, names the predefined enemies, starts it and gives the task the
  // section waits on. Its outcome goes into the outcome variable; then a victory goes on (after the
  // camera pans back onto the player), a defeat moves the script to the map-head's defeat section
  // and a flight goes back to the previous screen.
  core::Result<std::shared_ptr<StoryTask>> startBattle();

  [[nodiscard]] const BattleCounters& counters() const { return counters_; }
  void restoreCounters(const BattleCounters& counters) { counters_ = counters; }

private:
  class BattleTask;
  class EndedTask;

  core::Result<ScriptedBattle> enemies();
  void fightTalkedTo(ScriptedBattle& battle) const;
  // The rest of the section, which puts its fight's setup back, will not run: the fixed fight's
  // trigger and the predefined enemies go off here, or the next battle would take them for its own.
  void dropSetup();
  TaskStep afterBattle(BattleOutcome outcome);
  TaskStep afterFlight(bool counted);
  [[nodiscard]] bool fixedFight() const;
  [[nodiscard]] bool tamerless() const;

  StoryStatePort* state_;
  StoryBattlePort* battle_;
  ScreenHistory* screens_;
  StoryBattleRules rules_;
  BattleCounters counters_;
};

} // namespace dwe::game::story
