#pragma once

#include <BattleItems.hpp>
#include <BattleState.hpp>
#include <BattleSystemId.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "folder/BattleFormulas.hpp"

namespace dwe::ruleset {
class Random;
} // namespace dwe::ruleset

namespace dwe::game::battle {

class AttackFlights;
class BattleGround;
class HitParticles;
class StatusVisuals;
struct AllyResult;
struct BattleCore;
struct ScalingFactors;

// The controls a Battle offers, grouped by who drives them. Each is a base of Battle and reaches
// the battle's core through it; none holds anything of its own.
template <class Part>
class BattlePart {
protected:
  BattlePart() = default;
  [[nodiscard]] BattleCore& core();
  [[nodiscard]] const BattleCore& core() const;
};

// What the player orders: the commands, the Folder orders and the finisher.
class BattleCommands : public BattlePart<BattleCommands> {
public:
  // The player picks a menu command (battle_tick.c: handleCommands); in a Folder battle only flee
  // is one.
  core::Result<void> command(Command command);
  // The same for a commanded side: PartnerId, or RivalId in a versus match (vs_combat.c:
  // VS___tickVSInput: the command takes no delay; the finisher only once its gauge is full).
  core::Result<void> command(Command command, FighterId side);
  // Folder (combat-design.md §2): orders the technique in `slot` (FinisherSlot once the gauge is
  // full); a full queue replaces its last waiting order. No target: the side's current one, if the
  // move needs one.
  core::Result<void> order(std::size_t slot, std::optional<FighterId> target,
                           FighterId side = PartnerId);
  // Drops every waiting order of `side`; the one being executed goes on.
  core::Result<void> cancelOrders(FighterId side = PartnerId);
  // The stance `side` moves by from the next moment it positions itself (§2.9).
  core::Result<void> setStance(Stance stance, FighterId side = PartnerId);
  // Points `side` at `target` without ordering: its stance follows it and untargeted orders aim at
  // it (§2.2).
  core::Result<void> setTarget(FighterId target, FighterId side = PartnerId);
  // Why an order of `slot` would not go on now (None: it would), for the menu (§10.3).
  [[nodiscard]] OrderProblem orderProblem(std::size_t slot, FighterId side = PartnerId) const;
  // The Folder state of a fighter; nothing in the Classic battle.
  [[nodiscard]] const FolderFighter* folderOf(FighterId fighter) const;
  // The defense bar's capacity of a fighter now (6 x its current DEF); 0 in the Classic battle.
  [[nodiscard]] std::int32_t defenseBarCapacity(FighterId fighter) const;
  // The technique in `slot` of `side` as the Folder battle plays it: its functions, area, friendly
  // fire, reach and MP cost (§3.10, costo-mp.md); none in the Classic battle or for an empty slot.
  [[nodiscard]] std::optional<folder::Technique> folderTechnique(std::size_t slot,
                                                                 FighterId side = PartnerId) const;
  // A press of the finisher charge buttons during the partner's finisher aura (command_menu.c:
  // BTL_tickFinisherChargeup); at most one counts per frame. In a co-op battle it charges any
  // partner's finisher: its own player's press.
  void pressFinisherCharge();
  // Co-op: another player's press during a partner's aura (a cheer), at half the owner's rate
  // (apps/docs/architecture/coop-combat.md §4.5); with the owner's press the same frame only that
  // one counts.
  void cheerFinisher();
  // The commands the player can choose now.
  [[nodiscard]] const std::vector<Command>& menu() const;
  // A commanded side's (PartnerId, or RivalId in a versus match).
  [[nodiscard]] const std::vector<Command>& menuOf(FighterId side) const;
  // The MP the partner pays now for the move in its technique `slot` (battle_main.c:
  // BTL_setupMoveExecution: the brain's discount and the sick or injured surcharge; in the Folder
  // battle costo-mp.md's cost with the surcharge), or none for an empty slot.
  [[nodiscard]] std::optional<std::int32_t> partnerMoveCost(std::size_t slot) const;
  // The same for a co-op ally (or the partner).
  [[nodiscard]] std::optional<std::int32_t> partnerMoveCost(std::size_t slot, FighterId id) const;
};

// The tamer's bag and the items thrown from it, and where the player stands.
class BattleBag : public BattlePart<BattleBag> {
public:
  // Where the player stands now: it runs back as the battle opens (PlayerRetreat), and a fleeing
  // partner runs there.
  void movePlayer(Point point);
  // The tamer's bag (battle_tick.c: tamerTickBattle, inventory.c: addInventoryUI): it opens in a
  // battle with the tamer while the partner is not running away and no thrown item is on its way.
  // While it is open the partner takes no command; the battle goes on.
  // No bag in a tournament match (std_hud.c: STD_tickTamerTournament only gives orders), nor in a
  // fight set up with noItems.
  [[nodiscard]] bool bagAvailable() const;
  [[nodiscard]] bool bagOpen() const;
  core::Result<void> openBag();
  void closeBag();
  // Co-op: the bag of the player of `thrower` (the partner's is the one above).
  [[nodiscard]] bool bagOpen(FighterId thrower) const;
  core::Result<void> openBag(FighterId thrower);
  void closeBag(FighterId thrower);
  // Throws an item at the partner (main.c: startThrowingItem): the bag closes, the item leaves the
  // player's hand on frame releaseFrame of the throw and lands on the last of its flightFrames,
  // always on the partner (tickThrownItem). The defeat countdown waits while it flies.
  core::Result<void> throwItem(ThrownItem item);
  // Co-op: the player of `thrower` (the partner or an ally) throws at `target` (that partner or
  // another one), from where that player stands. One item in flight per player.
  [[nodiscard]] bool bagAvailableFor(FighterId thrower) const;
  core::Result<void> throwItem(ThrownItem item, FighterId thrower, FighterId target);
  [[nodiscard]] bool itemInFlight() const;
  // The frame of the thrown item's flight (itemThrowHeight, stepItemFlight), or none while no item
  // flies or it is still in the player's hand.
  [[nodiscard]] std::optional<std::int32_t> thrownItemFlightFrame() const;
  // Co-op: the item the player of `thrower` (the partner or an ally) threw, and its flight's frame.
  [[nodiscard]] const std::optional<ThrownItemState>& thrownItemOf(FighterId thrower) const;
  [[nodiscard]] std::optional<std::int32_t> thrownItemFlightFrame(FighterId thrower) const;
};

// What reaches into the battle from outside the fight: item effects on the partner, players who
// leave, the debug and route shortcuts to an end, and what the co-op side reads back.
class BattleInterventions : public BattlePart<BattleInterventions> {
public:
  // A debug shortcut to the end of the fight: every enemy takes damage enough to fall, which then
  // runs as a beating blow would (fainting, the victory, the drops, the stat gains). As a hit does,
  // the blow stops each enemy's own technique, so a shot still on its way reaches no one.
  void defeatEnemies();
  // Its opposite: the partner takes damage enough to fall (a route that checks a lost fight).
  void defeatPartner();
  void defeatPartner(FighterId partner);
  // A cup match's clock runs out now (a route that checks the time-up notice): the side that should
  // win (none: a draw) loses HP until its damage is less than the other's (or the same); nothing
  // outside a match.
  void runOutClock(std::optional<bool> partnerWins);
  // A duel's side gives up (its Run): the other side wins at once.
  void concede(FighterId side);
  // Co-op: an ally's player left the session: it fights on its own call, taking no more commands.
  void releaseAlly(FighterId ally);
  // The co-op allies' results once the battle finished (empty without allies).
  [[nodiscard]] const std::vector<AllyResult>& allyResults() const;
  // The co-op scaling the enemies have now (100 everywhere outside co-op); it changes when a
  // partner runs off (apps/docs/architecture/coop-difficulty.md §4: a knocked out one still
  // counts).
  [[nodiscard]] const ScalingFactors& scaling() const;
  // A players' side fighter's revive countdown so far (0 while it stands).
  [[nodiscard]] std::int32_t deathFramesOf(FighterId id) const;
  // Whether the HUD shows a fighter's HP bar: always the partner's, an enemy's for a while after
  // damage (battle_main.c: BTL_renderEnemyHPBars).
  [[nodiscard]] bool hpBarShown(FighterId fighter) const;
  // Item effects on the partner (item.c): restore HP and MP, cure its status effects, keep new ones
  // off, revive it after it fell (before the countdown ends).
  void restorePartner(std::int32_t hp, std::int32_t mp);
  void curePartnerStatus();
  void protectPartner();
  core::Result<void> revivePartner(std::int32_t hp);
};

// What runs beside the battle: its rolls, sparks and status visuals, the ground, clips and flights
// it plays on, and what it was set up with.
class BattleSurroundings : public BattlePart<BattleSurroundings> {
public:
  [[nodiscard]] BattleSystemId system() const;
  // Rolls from here on with the original's generator from its state (ruleset::Random::original),
  // for an oracle run: the original's state as its fight began gives the same first decisions.
  // The original's hit sparks (HitParticles) then roll from it too, and the effect scripts take
  // theirs from originalRolls().
  void useOriginalRolls(std::uint32_t state);
  // The battle's rolls when they are the original's (useOriginalRolls), for the effect scripts
  // that run with the battle (EffectRunner::useRolls); nothing otherwise.
  [[nodiscard]] ruleset::Random* originalRolls();
  // The hit sparks, the particles they leave on the fighters and their clouds, which the effect
  // scripts' attacker particles share (EffectRunner::useParticles), and the rolls they take: the
  // battle's with the original's, else their own.
  [[nodiscard]] HitParticles& hitParticles();
  [[nodiscard]] const HitParticles& hitParticles() const;
  [[nodiscard]] ruleset::Random& particleRolls();
  // Where the battle's rolls are (ruleset::Random::state), for a state trace to compare.
  [[nodiscard]] std::uint64_t rollState() const;
  // The ground the fighters walk on, which must outlive the battle; none keeps them within the
  // ruleset's arena radius.
  void setGround(const BattleGround* ground);
  // The clips of a fighter's model (motion.hpp): from then on its clips move it and time its
  // attacks, hit reactions, blocks and faint. A fighter without them walks at the ruleset's walk
  // speed and keeps the ruleset's animation lengths.
  void setClips(FighterId fighter, FighterClips clips);
  // When the techniques' attacks reach their targets (flights.hpp), which must outlive the battle;
  // none flies them at the ruleset's projectile speed.
  void setFlights(const AttackFlights* flights);
  // A hash of everything the next frames depend on (the fighters, the commands, the attacks in
  // flight, the finisher, the clock and the rolls): two battles that agree on it play on alike. A
  // versus match compares it each frame between the two machines.
  [[nodiscard]] std::uint64_t checksum() const;
  [[nodiscard]] const BattleRules& rules() const;
  [[nodiscard]] const MoveCatalog& moves() const;
  // What the fighters' statuses show over them now.
  [[nodiscard]] const StatusVisuals& statusVisuals() const;
};

extern template class BattlePart<BattleCommands>;
extern template class BattlePart<BattleBag>;
extern template class BattlePart<BattleInterventions>;
extern template class BattlePart<BattleSurroundings>;

} // namespace dwe::game::battle
