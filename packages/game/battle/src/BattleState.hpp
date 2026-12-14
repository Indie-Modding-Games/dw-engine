#pragma once

#include <BattleCombatant.hpp>
#include <BattleFighter.hpp>
#include <BattleFolderState.hpp>
#include <BattleItems.hpp>
#include <BattleMotion.hpp>
#include <BattleMoves.hpp>
#include <BattleWeather.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::battle {

// The player's commands, numbered as the original's (battle_tick.c: handleCommands); Technique4
// carries the fourth equipped technique (BattleCombatant.hpp), so the finisher moved to 12.
enum class Command : std::uint8_t {
  None = 0,
  Flee = 1,
  Attack = 2,
  YourCall = 3,
  Moderate = 4,
  Distance = 5,
  Defend = 6,
  Change = 7,
  Technique1 = 8,
  Technique2 = 9,
  Technique3 = 10,
  Technique4 = 11,
  Finisher = 12,
};

// What the battle needs to know about the partner beyond its combatant: the care values the rules
// read.
struct PartnerCondition {
  std::int32_t discipline = 0;
  std::int32_t tiredness = 0;
  bool sick = false;
  bool injured = false;
  // The moves it already knows, so it does not learn them again.
  std::vector<std::string> knownMoves;
};

// The partner's side of the menu and the commands (battle_setup.c, battle_tick.c).
struct CommandState {
  std::vector<Command> menu;
  Command buffered = Command::YourCall;
  Command current = Command::YourCall;
  std::int32_t delay = 0;
  bool changeTarget = false;
  // The two last targets the change command left (COMBAT_DATA player.unk5/unk7).
  std::array<std::optional<FighterId>, 2> changeHistory{};
  std::size_t changeTurn = 0;
  // The partner's own charge mode, which the commands other than attack and moderate bring back.
  ChargeMode savedChargeMode = ChargeMode::Normal;
};

// The rival's side of a versus match (vs_combat.c: COMBAT_DATA player.currentCommand[1],
// VS_DISCIPLINE[1]): a player commands it as the partner is commanded.
struct VersusRival {
  CommandState commands;
  std::int32_t discipline = 0;
};

// What the partner did in this battle, for the stat gains and the outcome (COMBAT_DATA player
// counters).
struct BattleCounters {
  std::int32_t attacks = 0;
  std::int32_t bigHits = 0;
  std::int32_t blocks = 0;
  std::int32_t statusesTaken = 0;
  // Some attack hit someone (HAS_TAKEN_DAMAGE): the injury roll after a victory needs it.
  bool anyoneHit = false;
  bool partnerHit = false;
};

// The finisher that freezes everyone while its aura plays (NO_AI_FLAG, FINISHING_ENTITY).
struct FinisherState {
  std::optional<FighterId> fighter;
  std::int32_t auraFrames = 0;
  // The slot of its aura in the status visuals (BTL_FINISHER_AURA_ID), which a lost finisher
  // removes; it is not cleared when the aura ends by itself.
  std::optional<std::size_t> auraSlot;
  std::int32_t charge = 0;
  bool charging = false;
};

// The item the tamer threw, on its way to the partner (main.c: tickThrownItem).
struct ThrownItemState {
  ThrownItem item;
  std::int32_t frames = 0;
  // The partner it flies to: the thrower's own, or in co-op an ally's.
  FighterId target = PartnerId;
};

// Another player's partner in a co-op battle (apps/docs/architecture/coop-combat.md §4): fighter
// `id`, commanded by player `owner` as the partner is by this one, with its own menu, counters,
// thrown item, countdown and flight. What the partner keeps in BattleState, an ally keeps here.
struct AllyState {
  FighterId id = 0;
  std::uint8_t owner = 0;
  CommandState commands;
  PartnerCondition condition;
  BattleCounters counters;
  // Where its player stands: it runs there when called back, and its items leave from there.
  Point tamer;
  std::optional<ThrownItemState> thrownItem;
  std::optional<std::int32_t> fleeFrames;
  std::int32_t deathFrames = 0;
  // Its player's bag is open (the ally takes no command meanwhile).
  bool bagOpen = false;
  // Its player left the session: it fights on its own call and takes no more commands.
  bool released = false;
};

// A tournament match's clock (std_main.c: STD_addFighterCounter, STD_tickFighterCounter): the
// seconds left, the frames counted (BATTLE_FRAME_COUNT, from 1) and the HP each side started with
// (STD_STARTING_HP), which the time-up judgement compares (STD_checkEndCondition).
struct MatchClock {
  std::int32_t seconds = 0;
  std::int64_t frames = 1;
  std::int32_t partnerStartHp = 0;
  std::int32_t enemyStartHp = 0;
};

// The fighters: the partner first, then the enemies, then the co-op allies.
struct BattleRoster {
  std::vector<Fighter> fighters;
  // The enemies' count, which the allies follow in the fighters.
  std::size_t enemies = 0;

  [[nodiscard]] Fighter& partner() { return fighters.front(); }
  [[nodiscard]] const Fighter& partner() const { return fighters.front(); }
  [[nodiscard]] std::size_t enemyCount() const { return enemies; }
  [[nodiscard]] bool isEnemy(FighterId id) const { return id >= 1 && id <= enemies; }
  // The players' side: the partner and the allies.
  [[nodiscard]] bool isPlayerSide(FighterId id) const { return id == PartnerId || id > enemies; }
  // Whether `self` fights `other`: everyone but itself, the allies of its own side and whoever is
  // gone. Enemies may hit each other, as in the original; partners never hit each other.
  [[nodiscard]] bool foes(FighterId self, FighterId other) const {
    return self != other && !fighters[other].gone() && !(isPlayerSide(self) && isPlayerSide(other));
  }
  // The living fighters other than `self` (battle_main.c: BTL_getRemainingEnemies): for the partner
  // the enemies, for an enemy the partner and the other enemies (and the allies, in co-op).
  [[nodiscard]] std::vector<FighterId> remainingOthers(FighterId self) const;
  // The enemies not yet defeated (battle_main.c: BTL_countLivingEnemies, BTL_isFighterDefeated for
  // each).
  [[nodiscard]] std::int32_t livingEnemies() const;
};

// The attacks out on the field and the techniques seen.
struct BattleShots {
  // The enemy techniques seen, the ones the partner may learn (COMBAT_DATA player.usedMoves).
  std::vector<MoveRef> seenMoves;
  std::vector<AttackInFlight> inFlight;
  std::array<std::optional<FlattenedShot>, FlattenedShotSlots> flattenedShots{};
};

// The battle's frame counters and waits.
struct BattleClocks {
  std::int64_t frame = 0;
  // The wait of the moves that share a cooldown (battle_main.c: FLEE_DISABLED[1]); in a tournament
  // match it is the partner's own, and `rivalSharedCooldown` the rival's (std_main.c:
  // P2_AOE_TIMER).
  std::int32_t sharedCooldown = 0;
  std::int32_t rivalSharedCooldown = 0;
  // A tournament match lands no more hits once a fighter has fainted (std_main.c:
  // STD_DISABLE_HITTING).
  bool hitsOff = false;
  // The frames no fighter could act in a battle without flee (Battle::endStalemate).
  std::int32_t stalemateFrames = 0;
  // Only in a tournament match.
  std::optional<MatchClock> matchClock;
};

// A wild evolution under way (BattleSetup::wildForms; mechanics/wild): each enemy's new form, the
// roll each one took, the enemy a low-HP battle marked, the one waiting for its change with the
// damage held off it, and the freeze's frame once the change began.
struct WildEvolutionState {
  std::vector<std::optional<Combatant>> forms;
  std::vector<bool> rolled;
  bool started = false;
  std::optional<FighterId> marked;
  std::optional<FighterId> pending;
  std::int32_t heldDamage = 0;
  std::int32_t waitFrames = 0;
  std::optional<std::int32_t> freezeFrame;
  std::optional<std::size_t> auraSlot;
  bool done = false;
  std::optional<std::pair<std::string, std::string>> evolved;
};

// While a wild evolution freezes the fight, the finisher's freeze names no fighter but this one, so
// everyone stands as during a finisher.
inline constexpr FighterId WildEvolutionFreezer = static_cast<FighterId>(-1);

// The tamer, its bag and the arena around the fighters.
struct BattleScene {
  // From the flee command on, the frames the partner has been running.
  std::optional<std::int32_t> fleeFrames;
  // After the partner faints, the frames left to revive it.
  std::int32_t deathFrames = 0;
  // The tamer's bag is open: the partner takes no command meanwhile (battle_tick.c:
  // handleCommands).
  bool bagOpen = false;
  std::optional<ThrownItemState> thrownItem;
  Point tamer;
  // The fighters stay within the arena radius of this point.
  Point arenaCenter;
  bool scripted = false;
  bool tamerless = false;
  // BattleSetup::noItems: no bag for anyone.
  bool noItems = false;
  // The field's weather (BattleSetup::weather).
  BattleWeather weather;
};

struct BattleState : BattleRoster, BattleShots, BattleClocks, BattleScene {
  CommandState commands;
  BattleCounters counters;
  FinisherState finisher;
  // Only in a versus match, which also runs on a match clock.
  std::optional<VersusRival> rival;
  // Only in a co-op battle: the other players' partners, fighters after the enemies.
  std::vector<AllyState> allies;
  std::optional<FolderState> folder;
  std::optional<WildEvolutionState> wildEvolution;
  // The ally that fighter `id` is, if it is one.
  [[nodiscard]] AllyState* allyOf(FighterId id);
  [[nodiscard]] const AllyState* allyOf(FighterId id) const;
  // The players' side's fighters still in the battle (not gone).
  [[nodiscard]] std::vector<FighterId> partnersIn() const;
  // The counters of a players' side fighter (none for an enemy).
  [[nodiscard]] BattleCounters* countersOf(FighterId id);
  [[nodiscard]] bool frozenByFinisher() const { return finisher.fighter.has_value(); }
  [[nodiscard]] bool versus() const { return rival.has_value(); }
  // A fighter a player commands: the partner, the rival in a versus match and the co-op allies.
  [[nodiscard]] bool commanded(FighterId id) const {
    return id == PartnerId || (rival.has_value() && id == RivalId) || allyOf(id) != nullptr;
  }
  // The commands of a commanded fighter.
  [[nodiscard]] CommandState& commandsOf(FighterId id);
  [[nodiscard]] const CommandState& commandsOf(FighterId id) const;
  // The frames a players' side fighter has been running off, if it was called back.
  [[nodiscard]] std::optional<std::int32_t>& fleeFramesOf(FighterId id);
  [[nodiscard]] const std::optional<std::int32_t>& fleeFramesOf(FighterId id) const;
  // Where the player of a players' side fighter stands.
  [[nodiscard]] Point tamerOf(FighterId id) const;
};

// The clip a fighter stands with (btl.c: startBattleIdleAnimation): weak while poisoned or at a
// fifth of its HP or less.
std::int32_t stanceClipOf(const Fighter& fighter);

// The squared distance between two points.
std::int64_t distanceSquared(Point a, Point b);

} // namespace dwe::game::battle
