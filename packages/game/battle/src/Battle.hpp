#pragma once

#include <BattleControls.hpp>
#include <BattleEvents.hpp>
#include <BattleMoves.hpp>
#include <BattleState.hpp>
#include <BattleStrategies.hpp>
#include <CoopScaling.hpp>
#include <CoreError.hpp>
#include <HitParticles.hpp>
#include <RulesetRandom.hpp>
#include <StatusVisuals.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::battle {

struct BattleCore;

// The battle runs at the original's 20 frames a second on its own fixed tick: the game clock stands
// still during a battle (tamer.c: startBattle), which then moves it on by a fixed amount
// (BattleResult::elapsedMinutes).
inline constexpr std::int32_t FramesPerSecond = 20;

// What a battle is for the session: the tournaments and the arena have their own results and
// autosave; a versus match (two players' partners) has no consequence at all.
enum class BattleKind : std::uint8_t { Normal, Tournament, Arena, Versus };

// A versus match (vs_combat.c): the one enemy is the other player's partner, which that player
// commands as the partner is commanded (Battle::command with RivalId). It needs a time limit, as a
// tournament match, and the clock, the end and the shared cooldowns follow the tournament's
// (VS__checkEndCondition, VS_DISABLE_HITTING, P2_AOE_TIMER). A victory is the first player's win.
struct VersusSetup {
  // VS_DISCIPLINE[1], from the rival's registered record.
  std::int32_t rivalDiscipline = 0;
  // A co-op friendly duel (apps/docs/architecture/coop-combat.md, "Friendly duels"): both sides
  // keep the normal menus with Run (Battle::concede), and the clock judges by the share of HP left.
  bool duel = false;
};

// Another player's partner fighting beside the partner in a co-op battle
// (apps/docs/architecture/coop-combat.md §4): its fighter (where it stands in `partner.position`),
// its care values, where its player stands, which player commands it and the stance it starts a
// Folder battle in.
struct AllySetup {
  Combatant partner;
  PartnerCondition condition;
  Point tamer;
  std::uint8_t owner = 0;
  Stance startStance = Stance::Aggressive;
};

struct BattleSetup {
  Combatant partner;
  PartnerCondition condition;
  // One to limits.max_enemies.
  std::vector<Combatant> enemies;
  // A battle of the story: no fleeing, and enemies spend no MP (btl.c: FLEE_DISABLED).
  bool scripted = false;
  // A battle without the tamer: the partner takes no commands (battle_tick.c: handleCommands,
  // trigger 2).
  bool tamerless = false;
  // The map it happens on: some maps give no drops.
  std::string map;
  // The minute of the hour it starts at, for the hour the battle may cross.
  std::int32_t startMinute = 0;
  // Where the tamer stands; a fleeing partner runs there.
  Point tamer;
  // Set by the session and handed back in the result. A tournament match gives no rewards and costs
  // no care, lives or time (the STD overlay has no end box: std_main.c: STD_deinitializeCombat).
  BattleKind kind = BattleKind::Normal;
  // A tournament match's clock in seconds (std_main.c: STD_addFighterCounter(99)): it ends the
  // fight when it runs out, and a fallen partner loses at once, with no time to revive it
  // (STD_checkEndCondition).
  std::optional<std::int32_t> timeLimit;
  // The resident that joins the city when this battle is won: in the original the map's script
  // decides it after the battle (a recruitment fight), so the session names it here and reads it
  // back in the result.
  std::optional<std::string> recruitOnVictory;
  // Only for BattleKind::Versus: the rival is commanded and both menus are the versus menus.
  std::optional<VersusSetup> versus;
  // A co-op battle's other partners, fighters after the enemies (none: the original battle). Each
  // is commanded as the partner is (Battle::command with its id), throws its own player's items
  // and gets its own result (Battle::allyResults).
  std::vector<AllySetup> allies;
  // Classic or Folder (apps/docs/architecture/folder-battle.md); a versus match is always Classic.
  BattleSystemId system = BattleSystemId::Classic;
  // The stance the partner starts a Folder battle in (the player's battle_start_stance option).
  Stance startStance = Stance::Aggressive;
  // A co-op battle's difficulty (apps/docs/architecture/coop-difficulty.md): the enemies' HP, MP,
  // offense and finisher grow with the partners that fight (the starter's and the allies) and the
  // helpers. Off, or one partner and no helper: the original numbers.
  CoopScaling coopScaling;
  // The chance in 100 of learning each technique the partner saw and can learn, instead of the
  // move table's (a randomized run's choice); nothing for the table's. The rolls stay the same.
  std::optional<std::int32_t> learnChance = std::nullopt;
  // What each enemy may evolve into mid-fight, by its place (a ruleset's wild_evolution, the
  // session's choice of fights); empty: no wild evolution.
  std::vector<std::optional<Combatant>> wildForms{};
  // The tamer's bag stays shut the whole fight (a resident challenge's no_items rule).
  bool noItems = false;
  BattleWeather weather{};
  // The player's battle bits option: a won battle's bits, after won_bits, times this (1 is the
  // original's).
  std::int32_t bitsMultiplier = 1;
};

enum class Outcome : std::uint8_t { Victory, Fled, Defeat };

// The stats in the order the original lists them (HP, MP, offense, defense, speed, brain).
enum class StatIndex : std::uint8_t { Hp, Mp, Offense, Defense, Speed, Brain };
inline constexpr std::size_t StatCount = 6;
using StatValues = std::array<std::int32_t, StatCount>;

// The battle's results. The battle never touches the partner: the session applies these.
// An item a beaten enemy leaves (battle_ui.c: battleStatsGainsAndDrops), with the enemy's species
// and where it stood: item.c: spawnDroppedItems lays it on the ground there once the end box
// closes.
struct Drop {
  std::string item;
  std::string species;
  Point position;

  friend bool operator==(const Drop&, const Drop&) = default;
};

// What a victory gives the partner and the player.
struct BattleSpoils {
  // On a victory: what each stat goes up by (battle_ui.c: battleStatsGainsAndDrops), the bits and
  // items won and the moves learned.
  StatValues statGains{};
  std::int32_t bits = 0;
  std::vector<Drop> drops;
  std::vector<std::string> learnedMoves;
  // battle_hud.c: BTL_appendCommandLearnedText: the menu entries the brain's raise opened, when it
  // reached a menu it was below (only the highest menu reached counts).
  std::vector<MenuEntry> commandsLearned;
  // battle_hud.c: BTL_appendMPBonusText: the MP discount, in percent, the brain's raise reached
  // when it was below it (0 for none).
  std::int32_t mpDiscountLearned = 0;
};

// What the battle does to the partner's care and the clock.
struct BattleCareEffects {
  // battle_ui.c: handleBattleInjury: the partner got injured.
  bool injured = false;
  // tamer.c: startBattle and partner_impl.c: handlePostBattleTiredness: what the outcome does to
  // the care values.
  CareChange care;
  std::int32_t foodChange = 0;
  // tamer.c: startBattle (a defeat): lives lost. The items lost are the inventory section's
  // (defeat.lost_percent).
  std::int32_t livesLost = 0;
  // tamer.c: advanceBattleTime: the minutes the clock moves on, and whether that ends an hour (an
  // hour of lifetime and the hourly care counters of the partner).
  std::int32_t elapsedMinutes = 0;
  bool hourCrossed = false;
  std::int32_t lifetimeHoursLost = 0;
};

struct BattleResult : BattleSpoils, BattleCareEffects {
  Outcome outcome = Outcome::Defeat;
  std::int64_t frames = 0;
  // The partner's HP and MP at the end, a defeat's too: the death map's script gives those back
  // (dg 212, section 0x48).
  std::int32_t partnerHp = 0;
  std::int32_t partnerMp = 0;
  // The partner's species, which the end box names in the injury line.
  std::string partnerSpecies;
  // What the partner did, for the session and the simulator.
  BattleCounters counters;
  // In a co-op battle: how this partner ended it when the team's outcome is not its own
  // (apps/docs/architecture/coop-combat.md §4.7, §4.8): it ran off, or it was knocked out for good.
  Departure departure = Departure::None;
  // The setup's kind, and the resident that joins the city now (only after a victory).
  BattleKind kind = BattleKind::Normal;
  std::optional<std::string> recruitJoined;
  // A tournament match: the clock ran out (the less damaged side won), or both sides fell or took
  // the same damage; a draw is a defeat (std_main.c: STD_deinitializeCombat(1, 1)).
  bool timeUp = false;
  bool draw = false;
  // The wild enemy that evolved in the fight: its species before and after.
  std::optional<std::pair<std::string, std::string>> wildEvolved;
};

// A co-op ally's part of the result: its player and what the battle left its partner (the bits,
// the drops and the recruit stay in the battle's own result).
struct AllyResult {
  std::uint8_t owner = 0;
  BattleResult result;
};

// One battle, frame by frame. A UI calls the inputs as the player acts and step() once per frame
// (or advance() with the real time); a simulator calls step() until finished(). The same setup,
// rules and seed play the same battle. Its controls come from its bases, grouped by who drives
// them (BattleControls.hpp); what it owns lives in its core.
class Battle : public BattleCommands,
               public BattleBag,
               public BattleInterventions,
               public BattleSurroundings {
public:
  // Prepares the battle (battle_setup.c: BTL_initializeCombat). The rules and the catalog must
  // outlive it.
  static core::Result<Battle> start(BattleSetup setup, const BattleRules& rules,
                                    const MoveCatalog& moves, BattleStrategies strategies,
                                    std::uint64_t seed);

  Battle(const Battle&) = delete;
  Battle& operator=(const Battle&) = delete;
  Battle(Battle&&) noexcept;
  Battle& operator=(Battle&&) noexcept;
  ~Battle();

  // Runs one frame and returns what happened in it, with what the inputs since the last frame did
  // first.
  const BattleEvents& step();
  // Runs the frames that `seconds` of real time hold and returns their events.
  BattleEvents advance(double seconds);
  // The same, also handing each frame's events to `onFrame` right after that frame, for what runs
  // in step with the battle's frames (the effect scripts).
  BattleEvents advance(double seconds, const std::function<void(const BattleEvents&)>& onFrame);

  [[nodiscard]] bool finished() const;
  [[nodiscard]] const std::optional<BattleResult>& result() const;
  [[nodiscard]] const BattleState& state() const;

private:
  template <class Part>
  friend class BattlePart;

  Battle(const BattleRules& rules, const MoveCatalog& moves, BattleStrategies strategies,
         std::uint64_t seed);

  std::unique_ptr<BattleCore> core_;
};

} // namespace dwe::game::battle
