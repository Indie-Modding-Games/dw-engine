#pragma once

#include <BattleCombatant.hpp>
#include <BattleMotion.hpp>
#include <BattleMoves.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace dwe::game::battle {

// Fighters are numbered as in the original: the partner is 0 and the enemies 1 to 3. A co-op battle
// (apps/docs/architecture/coop-combat.md) adds the other players' partners after the enemies, so
// the partner and the enemies keep their numbers.
using FighterId = std::size_t;
inline constexpr FighterId PartnerId = 0;
// In a versus match (vs_combat.c) the other player's partner is fighter 1.
inline constexpr FighterId RivalId = 1;

// What a fighter's body is doing, which the UI turns into an animation and the rules read back: a
// standing fighter is harder to hit, a walking one keeps a wider distance, an attacking one is
// always hit (the original reads its animation ids for these).
enum class Pose : std::uint8_t {
  Standing,
  Walking,
  Attacking,
  Charging,
  HitReaction,
  Blocking,
  Stunned,
  Squashed,
  Disobeying,
  Fainting,
  Fainted,
};

// The sprites a flattened fighter is drawn as instead of its model (model.c: renderFlatDigimon,
// entity->flatSprite): two walking frames that take turns, its shot and its hurt frame.
enum class FlatSprite : std::uint8_t { Walk = 0, WalkAlt = 1, Shot = 2, Hurt = 3 };

// How a fighter's flattening shows (battle_main.c: BTL_applyFlattenScale): the scale of its body
// across (x and z) and up, and the paper sprite it is drawn as, if any. The scale is 1 outside the
// squash at each end of the flattening.
struct FlatLook {
  float across = 1.0F;
  float up = 1.0F;
  std::optional<FlatSprite> sprite;
  // renderFlatDigimon's entity->flatTimer: the frames the walking sprite has shown, which turns it
  // each tenth.
  std::int32_t walkFrames = 0;
};

// The body scale BTL_applyFlattenScale sets for a flattening timer (BTL_applyStretchScale,
// BTL_applySquashScale): stretches and squashes that grow faster toward the middle, the body
// gone at 4 and growing back to its size from 3 to 0. Nothing outside 0 to 63, where the original
// leaves the scale as it was.
struct FlattenScale {
  float across = 1.0F;
  float up = 1.0F;
};
[[nodiscard]] std::optional<FlattenScale> flattenScale(std::int32_t flatFrames);

// The animation a fighter shows, by the original's animation id (anim.c: startAnimation; the same
// ids for every species, the moves' from FirstMoveAnimation on): what the view plays on its model.
// The battle picks it as the original starts it; nothing here draws.
struct ShownClip {
  std::int32_t clip = 0;
  // Grows each time the original starts the clip, even the same one again (startAnimation restarts
  // it).
  std::uint32_t starts = 0;
  // The clip stands on its frame (the original clears animFlag bit 0): a stun, a finisher's aura,
  // and a hit or a block while the invulnerability lasts.
  bool frozen = false;
  // The pose it was picked for.
  Pose pose = Pose::Standing;
  // The clip's frames played (anim.c: animFrame): its root motion and its end go by it.
  std::size_t frame = 0;
  // The flattening's scale and sprite.
  FlatLook flat;
};

// A unit vector scaled by FacingScale: where a fighter looks.
struct Facing {
  std::int32_t x = 0;
  std::int32_t z = 0;
};
inline constexpr std::int32_t FacingScale = 4096;

// The stats a fighter fights with: the combatant's, after the sickness penalty and with the buffs
// of the battle.
struct FighterStats {
  std::int32_t maxHp = 0;
  std::int32_t maxMp = 0;
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
  std::int32_t brain = 0;
};

// The status effects on a fighter and their timers (battle_main.c: BTL_tickStatusEffects).
struct StatusState {
  bool poisoned = false;
  std::int32_t poisonFrames = 0;
  bool confused = false;
  std::int32_t confusionFrames = 0;
  bool stunned = false;
  std::int32_t stunFrames = 0;
  // Flattening: the timer is -1 from the hit until its reaction ends, then counts the squash, the
  // flattened time and the recovery; `flattened` is the middle part.
  bool flattened = false;
  std::int32_t flatFrames = 0;
  // A protection item keeps new effects off for the rest of the battle.
  bool protectedFromStatus = false;

  [[nodiscard]] bool any() const { return poisoned || confused || stunned || flattened; }
};

// An attack a guard took (battle_main.c: BTL_addBlockedAttack keeps the attack's effect id and its
// sub-effect in FighterData table1 and table2). The original's effect id is one per fighter and
// equipped move, the same each time it casts it; every flattened fighter's shot shares effect
// 0x179, whoever fires it (no caster here). The battle's moves have one hit each.
struct BlockedAttack {
  std::optional<FighterId> caster;
  MoveRef move = 0;

  friend bool operator==(const BlockedAttack&, const BlockedAttack&) = default;
};

// An attack on its way: from the moment the attacker's animation releases it until it reaches a
// fighter.
struct AttackInFlight {
  FighterId attacker = 0;
  FighterId defender = 0;
  // The technique it carries from its release: the original finds it again from the attack's effect
  // (battle_main.c: BTL_getAttackTech: the caster's effect slot that matches, or the flattened
  // fighter's shot, effect 0x179, technique 0x79 = the ruleset's flattened_shot).
  MoveRef move = 0;
  Point origin;
  std::int32_t framesLeft = 0;
  // An attack whose flight the move's effect script decides (AttackFlights): the attack frame it is
  // on (0 the frame it started) and the attacker's clip, to ask again each frame where both stand.
  std::optional<std::int32_t> age;
  std::optional<std::int32_t> clip;
  // Where the effect touches the defender (addAttackObject's position), which it turns to as it
  // is hit or blocks. Without one it turns to the attacker: where it stands as the hit lands for a
  // followed effect, its place at the release otherwise.
  std::optional<Point> hitPoint;
  // Where the effect touches, in the original's axes (x, y down, z the world's negated): the
  // spark of a hit or a block bursts there (createParticleFX's position).
  std::optional<std::array<std::int32_t, 3>> touch;
  // The attack frames on which its effect turns the attacker to the defender (EffectLanding).
  std::vector<std::int32_t> facingTarget;
  // The fighter the effect aims at when the defender is a bystander it touches on its way
  // (AttackFlights::landingOn); nothing when it aims at the defender.
  std::optional<FighterId> aim;
  // The later attack frames on which the effect touches the defender again (EffectLanding), and
  // whether it already touched it once: a later contact reaches a fighter that blocked, and passes
  // one still in its hit reaction by.
  std::vector<std::int32_t> laterContacts;
  bool contacted = false;
  // The attack frame after which a hit on the attacker no longer stops it (EffectLanding).
  std::optional<std::int32_t> committed;
  // Released before the attacker's first technique hit: it carries first_hit_damage_percent.
  bool firstHit = false;
};

// An attack just released from `origin`: no flight frames, landing nor contact yet.
[[nodiscard]] inline AttackInFlight releasedAttack(FighterId attacker, FighterId defender,
                                                   MoveRef move, const Point& origin) {
  AttackInFlight flight;
  flight.attacker = attacker;
  flight.defender = defender;
  flight.move = move;
  flight.origin = origin;
  return flight;
}

// battle_effect.c: BTL_addAuraProjectile, BTL_tickAuraProjectile: the shot a flattened fighter
// fires. It leaves from in front of its chest, flies straight the way the fighter faced and lands
// on the first other fighter whose body its box touches, or fades after its frames.
struct FlattenedShot {
  FighterId attacker = 0;
  MoveRef move = 0;
  // Where it is on the battle's ground, and its height over it (half the attacker's).
  Point at;
  std::int32_t height = 0;
  // Its step each frame on the ground, and the way it flies, which its sprite lies along.
  Point step;
  Facing facing;
  // The frames it has flown: 1 on the frame it leaves.
  std::int32_t frame = 0;
};
// BTL_initializeAuraProjectiles: eight at a time; one more is not fired.
inline constexpr std::size_t FlattenedShotSlots = 8;

// The attack a fighter is performing.
struct ActiveAttack {
  MoveRef move = 0;
  std::optional<FighterId> target;
  std::int32_t frame = 0;
  std::int32_t length = 0;
  std::int32_t releaseFrame = 0;
  bool released = false;
  // The battle follows the move's effect: the attack leaves as it starts and lands when the
  // effect's hit checks touch the defender, whatever the move's reach.
  bool followed = false;
};

// How a players' side fighter left a co-op battle that goes on
// (apps/docs/architecture/coop-combat.md §4.7, §4.8).
enum class Departure : std::uint8_t { None, Fled, KnockedOut };

// What a fighter is: its combatant, moves, stats and the HP and MP it has left.
struct FighterBody {
  Combatant combatant;
  // The equipped moves, resolved in the catalog.
  std::array<std::optional<MoveRef>, EquippedSlots> moves{};
  FighterStats stats;
  // The stats as they came in, before the sickness penalty and the buffs (for the stat gains).
  CombatStats startStats;
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  // Damage and MP spending not applied yet: the HP drains a little each frame (utils.c:
  // damageTick).
  std::int32_t pendingDamage = 0;
  std::int32_t pendingMp = 0;
};

// Where a fighter is and how its body moves.
struct FighterMotion {
  Point position;
  Facing facing;
  Pose pose = Pose::Standing;
  // The clips of its model (motion.hpp); none for a fighter the battle has no model for, which then
  // walks at the ruleset's walk speed and keeps the ruleset's animation lengths.
  std::shared_ptr<const FighterClips> clips;
  // Walking speed in percent of its clips' or the ruleset's: 100 but in a Folder battle, where VEL
  // sets it (§6.4).
  std::int32_t moveScalePercent = 100;
  // The root motion's fraction of a unit, in 1 / FacingScale (anim.c: anim.locX, locZ, which keep
  // 15 bits below the location): x's from 0 up, z's from 0 down (world z runs against the
  // original's, where the location rounds down).
  Point rootRemainder;
  // This frame's root step is held (anim.c: animFlag bit 1): the step ahead runs into something
  // (battle_main.c: BTL_tickFighterAction) or every way is blocked (map.c: collisionGrace).
  bool rootHeld = false;
  // The ways collisionGrace found blocked before the free one it turns to (anim.c: animFlag bits
  // 3 to 6), bit q for the quarter turn q * 0x400: the root step drops its move along any of them.
  std::uint8_t blockedWays = 0;
  std::int32_t poseFrames = 0;
  ShownClip shown;
};

// Whom a fighter goes for and the move it plans.
struct FighterPlan {
  std::optional<FighterId> target;
  // It goes for whoever hit it last (FIGHTER_FLAG_10).
  bool chasingAttacker = false;
  ChargeMode chargeMode = ChargeMode::Normal;

  // The plan: a queued move and how far it reaches (-1 inactive, 0 none).
  bool planned = false;
  std::optional<MoveRef> queuedMove;
  // The move it began last (for a ruleset's enemy_variety).
  std::optional<MoveRef> lastMove;
  std::int32_t moveRange = 0;
  std::int32_t outOfRangeFrames = 0;
  // A step backing away hit something: it turns gradually now (battle_main.c:
  // hasCollidedWhileDistanceCmd).
  bool collidedWhileBacking = false;
  bool chargingUp = false;
  bool coolingDown = false;
  std::int32_t cooldown = 0;
  std::int32_t disobeyFrames = 0;
  bool disobeying = false;
};

// The attack a fighter makes and the ones that reach it.
struct FighterClash {
  std::optional<ActiveAttack> attack;
  bool knockedBack = false;
  // The last hit came from behind: it turned its back to the attack (battle_main.c:
  // BTL_handleHitReaction).
  bool hitFromBehind = false;
  bool blocking = false;
  // A fighter that was just hit takes no other attack until its reaction ends.
  bool struck = false;
  std::int32_t invulnerableFrames = 0;
  // The attacks that reached it, one handled a frame.
  std::vector<AttackInFlight> incoming;
  // The attacks its guard took since the guard went up, each sparking once (battle_main.c:
  // BTL_addBlockedAttack); emptied as the guard drops (BTL_clearBlockedAttacks).
  std::vector<BlockedAttack> blockedAttacks;
  // Whether a technique of its has hit, which ends first_hit_damage_percent.
  bool firstHitSpent = false;
};

// A fighter's statuses, buffs and finisher gauge.
struct FighterGauges {
  StatusState status;

  std::int32_t speedReserve = 0;
  std::int32_t buffsLeft = 0;
  std::int32_t buffPriority = 0;
  std::int32_t finisherProgress = 0;
  std::int32_t finisherGoal = 0;
};

struct Fighter : FighterBody, FighterMotion, FighterPlan, FighterClash, FighterGauges {
  bool fainted = false;
  // Out of a co-op battle that goes on without it: it ran off, or its countdown ran out. Nobody
  // targets it and it does nothing more (never with one partner: the battle ends instead).
  Departure departure = Departure::None;
  // Frames since its HP bar last showed damage (battle_main.c: BTL_renderEnemyHPBars); it starts
  // hidden.
  std::int32_t hpBarFrames = 0;

  // Out of the fight: the damage on its way is enough to beat it (battle_main.c:
  // BTL_isFighterDefeated).
  [[nodiscard]] bool defeated() const { return hp - pendingDamage <= 0; }
  [[nodiscard]] bool hasFinisher() const { return moves[FinisherSlot].has_value(); }
  [[nodiscard]] bool gone() const { return departure != Departure::None; }
};

} // namespace dwe::game::battle
