#pragma once

#include <CoreError.hpp>
#include <EntryClass.hpp>
#include <Ruleset.hpp>
#include <Specialties.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "BattleAftermathRules.hpp"
#include "BattleExtraRules.hpp"
#include "BattleModeRules.hpp"

namespace dwe::game::battle {

// The `battle` section of a ruleset (packages/content/packs/game/rules/original/battle.yaml,
// packages/content/schemas/ruleset_battle.schema.json). Times are battle frames, 20 a second;
// distances are world units and the ones the original compares squared keep the _squared name;
// percentages go from 0 to 100. Nothing has a default here: every number comes from the ruleset
// (docs/reference/battle.md).

inline constexpr std::string_view SectionName = "battle";

struct BattleStrategyRegistries;

// How many specials (elements) the battle section's affinity table has: the base game's. A
// ruleset's `specialties` section adds more after them (applyRulesetAdditions).
inline constexpr std::size_t SpecialCount = 7;

// The original's oddities, each a flag of `quirks:` (docs/reference/battle.md, "Rarezas").
namespace quirk {
inline constexpr std::string_view CommandDelayDiscarded = "command_delay_discarded";
inline constexpr std::string_view ScriptedEnemiesFreeMp = "scripted_enemies_free_mp";
inline constexpr std::string_view ScriptedBattleEveryoneJoins = "scripted_battle_everyone_joins";
} // namespace quirk

// The strategies the section names.
struct StrategyNames {
  std::string partnerAi;
  std::string enemyAi;
  std::string damage;
  std::string obedience;
};

struct LimitRules {
  std::int32_t maxEnemies = 0;
  std::int32_t pendingDamageCap = 0;
  std::int32_t statCap = 0;
};

// One step of the gradual damage: while the pending damage is above `above`, `amount` of it goes
// each frame.
struct DamageTickStep {
  std::int32_t above = 0;
  std::int32_t amount = 0;
};

// An affinity (in tenths) mapped to another number.
using AffinityMap = std::vector<std::pair<std::int32_t, std::int32_t>>;

struct AffinityRules {
  // factors[move special][defender special], in tenths: the section's SpecialCount × SpecialCount,
  // then the ruleset's added specialties.
  std::vector<std::vector<std::int32_t>> factors;
  // The ruleset's added specialties, special SpecialCount onwards: their names, icons and sparks.
  std::vector<ruleset::AddedSpecialty> added;
  std::int32_t emptySlot = 0;
  AffinityMap moveWeightBonus;
  AffinityMap targetScore;
};

struct BuffRule {
  std::string move;
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
};

struct BuffUseTier {
  std::int32_t brain = 0;
  std::int32_t uses = 0;
};

struct BuffUseRules {
  std::int32_t perBrain = 0;
  std::int32_t base = 0;
  std::vector<BuffUseTier> tiers;
};

struct MoveRules {
  std::int32_t mpCostMultiplier = 0;
  // The finishers: the original's moves finisher_first_index to finisher_last_index, and those
  // finisher_ids names.
  assets::EntryClass finishers;
  // The moves a partner can learn: the original's below learnable_below_index, and those
  // learnable_ids names.
  assets::EntryClass learnable;
  std::string counter;
  std::string flattenedShot;
  std::int32_t speedReserveFloor = 0;
  std::int32_t sharedCooldownFrames = 0;
  std::vector<BuffRule> buffs;
  BuffUseRules buffUses;
  std::vector<std::pair<std::string, std::string>> learnedTogether;
};

struct SpeedReserveRules {
  std::int32_t start = 0;
  std::int32_t cap = 0;
  std::int32_t gainEveryFrames = 0;
  std::int32_t gainPerSpeed = 0;
  std::int32_t gainBase = 0;
};

struct PacingRules {
  std::int32_t afterAttackFrames = 0;
  std::int32_t noMoveFrames = 0;
  std::int32_t rangedPatienceFrames = 0;
  std::int32_t rangedBandPercent = 0;
  std::int32_t flattenedShotEveryFrames = 0;
  std::int32_t flattenedShotFrames = 0;
  std::int32_t flattenedShotReleaseFrame = 0;
  // The shot itself (BTL_tickAuraProjectile): its speed a frame, the frames it lives and the half
  // sizes of its box, across and up.
  std::int32_t flattenedShotSpeed = 0;
  std::int32_t flattenedShotLifeFrames = 0;
  std::int32_t flattenedShotHalfWidth = 0;
  std::int32_t flattenedShotHalfHeight = 0;
};

// How close a fighter stays to its target while it waits, beyond the contact range.
struct DistanceBand {
  std::int64_t nearSquared = 0;
  std::int64_t farSquared = 0;
};

struct SpacingRules {
  std::int32_t contactMargin = 0;
  DistanceBand standing;
  DistanceBand walking;
  std::int64_t keepAwayMarginSquared = 0;
  std::int64_t keepAwayWalkingSquared = 0;
};

struct CommandDelayRules {
  std::int32_t lowDisciplineBelow = 0;
  std::int32_t lowBase = 0;
  std::int32_t lowDivisor = 0;
  std::int32_t highBase = 0;
  std::int32_t highDivisor = 0;
  std::int32_t highScale = 0;
};

struct ObedienceRules {
  std::int32_t brainBelow = 0;
  std::int32_t rollBrainDivisor = 0;
  std::int32_t rollPeriodFrames = 0;
  std::int32_t partnerChanceBase = 0;
  std::int32_t enemyChanceBrain = 0;
  std::int32_t enemyChanceDivisor = 0;
  std::int32_t idleFrames = 0;
  // By charge mode: aggressive, normal, cautious, none.
  std::array<std::int32_t, 4> retargetChances{};
  std::int32_t enemyFollowAttackerPercent = 0;
  CommandDelayRules commandDelay;
};

// An entry of the battle menu as the ruleset names it; `Techniques` stands for the equipped
// techniques.
enum class MenuEntry : std::uint8_t {
  Finisher,
  Flee,
  YourCall,
  Attack,
  Moderate,
  Distance,
  Defend,
  Change,
  Techniques
};

struct MenuTier {
  std::int32_t brain = 0;
  std::vector<MenuEntry> entries;
};

struct PartnerAiRules {
  std::int32_t statusTargetBrain = 0;
  std::int32_t switchMargin = 0;
  std::int32_t scoredTargetBrain = 0;
  std::array<std::int32_t, 4> powerWeights{};
  std::array<std::int32_t, 4> mpWeights{};
  std::array<std::int32_t, 4> reachWeights{};
  std::int32_t evenWeight = 0;
  std::int32_t emptySlotWeight = 0;
  std::int32_t areaBrain = 0;
  std::int32_t areaMinEnemies = 0;
  std::array<std::int32_t, 3> areaWeightPerEnemy{};
  std::int32_t lowHpPercent = 0;
  std::int32_t buffPriorityBrainDivisor = 0;
  std::int32_t buffPriorityBase = 0;
  std::int32_t buffPriorityDecayFrames = 0;
  std::int32_t confusedAirPercent = 0;
  std::int32_t confusedSwingPercent = 0;
  std::int32_t confusedTurnRoll = 0;
  std::int32_t confusedTurnFrom = 0;
};

struct EnemyAiRules {
  std::int32_t areaWeight = 0;
  // A tournament rival (std_main.c: STD_tickEnemyAI) is cautious one time in this many at each
  // decision; otherwise it rolls aggressive or normal.
  std::int32_t matchCautiousRoll = 0;
};

struct HitRules {
  std::int32_t alwaysHitBelowLevel = 0;
  std::int32_t accuracyDivisor = 0;
  std::int32_t attackerSpeedDivisor = 0;
  std::int32_t speedScale = 0;
  std::int32_t standingEvasionPercent = 0;
  std::int32_t blockFrames = 0;
  std::int32_t blockedMeleeMinPercent = 0;
  std::int32_t blockedMeleeMaxPercent = 0;
  std::int32_t bigHitPercent = 0;
};

struct DamageRules {
  std::int32_t affinityDivisor = 0;
  std::int32_t differenceCap = 0;
  std::int32_t powerScale = 0;
  std::int32_t varianceMin = 0;
  std::int32_t varianceMax = 0;
  std::int32_t counterDefensePercent = 0;
  std::int32_t finisherChargeDivisor = 0;
  std::int32_t enemyFinisherMin = 0;
  std::int32_t enemyFinisherMax = 0;
  std::int32_t min = 0;
  std::int32_t max = 0;
  // An engine improvement: the partner's hits and the hits on it, in percent of the formula's
  // damage, before min and max (100, the original's, when the section has none; the difficulty
  // changes them).
  std::int32_t partnerDealtPercent = 100;
  std::int32_t partnerTakenPercent = 100;
};

struct StatusRules {
  std::int32_t poisonEveryFrames = 0;
  std::int32_t poisonMinPercent = 0;
  std::int32_t poisonMaxPercent = 0;
  std::int32_t confusionMinFrames = 0;
  std::int32_t confusionMaxFrames = 0;
  std::int32_t stunMinFrames = 0;
  std::int32_t stunMaxFrames = 0;
  std::int32_t flattenTransitionFrames = 0;
  std::int32_t flattenMinFrames = 0;
  std::int32_t flattenMaxFrames = 0;
};

struct FinisherRules {
  std::int32_t goalBase = 0;
  std::int32_t perFrame = 0;
  std::int32_t perAttack = 0;
  std::int32_t perBlock = 0;
  std::int32_t perBlockedAttack = 0;
  std::int32_t progressDivisor = 0;
  std::int32_t auraFrames = 0;
  std::int32_t chargePerPress = 0;
  std::int32_t chargeCap = 0;
};

// The item the tamer throws (main.c: startThrowingItem, tickThrownItem): it leaves the hand at this
// frame of the throw and lands on the partner flightFrames later.
struct ItemThrowRules {
  std::int32_t releaseFrame = 0;
  std::int32_t flightFrames = 0;
};

// What the battle's HUD shows (battle_main.c: BTL_renderEnemyHPBars).
struct HudRules {
  // An enemy's HP bar shows after it takes damage, until this many frames pass with no hit reaction
  // and no damage left to drain.
  std::int32_t enemyHpBarFrames = 0;
  // battle_ui.c: createPostBattleStatsBox: the end box waits this many frames before the stats
  // count up (POST_BATTLE_STATS_TIMER), a point a frame.
  std::int32_t endCountDelayFrames = 0;
  // battle_hud.c: BTL_drawBattleEndText: a line of the end box waits this many frames, or a press,
  // before the next one (BATTLE_END_WAIT_FRAMES).
  std::int32_t endWaitFrames = 0;
};

// Engine values for what the original's animations and map collision decide (Gap until measured).
struct TimingRules {
  std::int32_t attackFrames = 0;
  std::int32_t hitFrame = 0;
  std::int32_t hitReactionFrames = 0;
  std::int32_t blockAnimationFrames = 0;
  std::int32_t faintFrames = 0;
  std::int32_t walkSpeed = 0;
  std::int32_t projectileSpeed = 0;
  std::int32_t arenaRadius = 0;
  // map.c: entityCheckCollision: the combat area, a rectangle of the screen around its centre, and
  // how high over the ground the upper corner it tests is.
  std::int32_t combatAreaWidth = 0;
  std::int32_t combatAreaHeight = 0;
  std::int32_t combatAreaCornerHeight = 0;
  // How far a frame a fighter out of the picture comes back toward the fight; 0 leaves it there.
  std::int32_t unseenReturnStep = 0;
  // battle_setup.c: BTL_handleBattleIntro: the player runs back (animation 3, this far a frame,
  // its radius the box the area test uses) until its step leaves the combat area, which is this
  // big while it follows its way back and this big on the last stretch to where it entered the map.
  std::int32_t retreatStep = 0;
  std::int32_t retreatRadius = 0;
  std::int32_t retreatTrailAreaWidth = 0;
  std::int32_t retreatTrailAreaHeight = 0;
  std::int32_t retreatEntryAreaWidth = 0;
  std::int32_t retreatEntryAreaHeight = 0;
};

// What the techniques' effect scripts read of the fighters (battle_effect.c): the species whose
// bone-list entries each variant uses (effect_common.c: getOriginalType and its table);
// one not listed is its own.
struct EffectRules {
  std::map<std::string, std::string, std::less<>> originalTypes;

  [[nodiscard]] std::string_view originalTypeOf(std::string_view species) const {
    const auto found = originalTypes.find(species);
    return found != originalTypes.end() ? std::string_view{found->second} : species;
  }
};

// The section's rules grouped by concern; BattleRules gathers them so callers name a rule directly.
struct BattleCoreRules {
  StrategyNames strategies;
  LimitRules limits;
  std::vector<DamageTickStep> damageTick;
  AffinityRules affinity;
  MoveRules moves;
};

struct BattleMotionRules {
  SpeedReserveRules speedReserve;
  PacingRules pacing;
  SpacingRules spacing;
  TimingRules timing;
};

struct BattleCommandRules {
  ObedienceRules obedience;
  std::vector<MenuTier> menus;
  // A versus match's menus by brain (vs_combat.c: VS__combatInit, VS__COMMANDS): no flee and no
  // change. Empty in a ruleset without them: the battle menus then serve, without those two.
  std::vector<MenuTier> versusMenus;
  PartnerAiRules partnerAi;
  EnemyAiRules enemyAi;
};

struct BattleStrikeRules {
  HitRules hit;
  DamageRules damage;
  StatusRules status;
  FinisherRules finisher;
  ItemThrowRules itemThrow;
};

struct BattleRules : BattleCoreRules,
                     BattleMotionRules,
                     BattleCommandRules,
                     BattleStrikeRules,
                     BattleAftermathRules,
                     BattleModeRules {
  HudRules hud;
  ruleset::Quirks quirks;
  EffectRules effects;
  BattleExtraRules extras;
};

// Reads the `battle` section. The errors name the file, line and column.
core::Result<BattleRules> readBattleRules(const ruleset::Section& section);

// Reads the section of a ruleset by name, with applyRulesetAdditions.
core::Result<BattleRules> readBattleRules(const ruleset::Ruleset& ruleset);

// What a ruleset's optional sections add to its battle section: the specialties after the base
// game's (`specialties`, their chart rows and columns) and the extras (`battle_extras`).
core::Result<void> applyRulesetAdditions(BattleRules& rules, const ruleset::Ruleset& ruleset);

// The kind of hit spark a technique of the special shows: its own for a base one, the one an added
// specialty names, else the special itself (no colour).
std::int32_t sparkKindOf(const AffinityRules& affinity, std::int32_t special);

// An ordinary technique's power for an offense - defense difference (battle_main.c:
// BTL_calculateDamage), with the ruleset's stat_scaling past the difference cap.
[[nodiscard]] std::int64_t ordinaryPower(const BattleRules& rules, std::int32_t power,
                                         std::int32_t offense, std::int32_t defense);
// The ruleset's added specialty a special names; none for a base one.
[[nodiscard]] const ruleset::AddedSpecialty* addedSpecialtyOf(const AffinityRules& affinity,
                                                              std::int32_t special);

// The check of the section for the RulesetStore: it reads it and checks that every strategy it
// names exists, among the registries' or the original ones.
core::Result<void> checkBattleSection(const ruleset::Section& section);
core::Result<void> checkBattleSectionWith(const ruleset::Section& section,
                                          const BattleStrategyRegistries& registries);

// The affinity of a move's special against a defender's special, in tenths; `emptySlot` when the
// defender has none.
std::int32_t affinityOf(const AffinityRules& affinity, std::int32_t moveSpecial,
                        std::int32_t defenderSpecial);

// A move special's affinities against a defender's specials, summed, an empty slot's for each one
// it lacks (battle_main.c: BTL_calculateDamage); `divisor` (DamageRules::affinityDivisor) is even.
std::int32_t affinitySum(const AffinityRules& affinity, std::int32_t moveSpecial,
                         std::span<const std::optional<std::int32_t>> defenderSpecials);

// How a sum compares with the even one (an engine addition for the damage arrows): 2 a big
// advantage (at least 5/3 of it), 1 an advantage (4/3), -1 a disadvantage (4/5 or less), -2 a big
// one (under half), 0 none.
std::int32_t advantageOf(std::int32_t sum, std::int32_t divisor);

// Looks a value up in an affinity map; 0 when the affinity is not listed.
std::int32_t mapAffinity(const AffinityMap& map, std::int32_t affinity);

} // namespace dwe::game::battle
