#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/partner/effects.hpp>
#include <dwe/game/partner/events.hpp>
#include <dwe/game/partner/rules.hpp>
#include <dwe/game/partner/species.hpp>
#include <dwe/game/partner/state.hpp>
#include <dwe/ruleset/game_clock.hpp>
#include <dwe/ruleset/random.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::game::partner {

// What a training session gave.
struct TrainingResult {
  StatBlock gains;
};

// The partner: its state and the care, life and training rules that change it
// (apps/docs/reference/care.md). Time comes from ruleset::GameClock: tick runs the care rules on
// every frame the clock crossed, so a fast-forward of days does the same as playing them. Commands
// come from the player (feed, scold, sleep...) and from the session (battles, time skips,
// evolution). What happened comes out as events.
class Partner {
public:
  // The rules, the species and the random numbers are the partner's for its lifetime; the seed
  // makes a raising repeatable.
  Partner(const PartnerRules& rules, const SpeciesTable& species, std::uint64_t seed);

  // Starts a new game with a species and its stats (initializePartner).
  core::Result<void> start(std::string_view species, const PartnerStats& stats,
                           const ruleset::GameClock& clock);

  // Takes a loaded state. A species that is not installed any more is played by the last
  // installed form of its line, or by `lastResort` (the new game's partner) when no form of it is,
  // and the save keeps the original (D11).
  core::Result<void> restore(PartnerState state, std::string_view lastResort = {});

  // New rules after a ruleset change; the state stays.
  void setRules(const PartnerRules& rules) { rules_ = &rules; }

  // Where the partner's random numbers are, for the session's save: a loaded game rolls what the
  // saved one would.
  [[nodiscard]] std::uint64_t randomState() const { return random_.state(); }
  void restoreRandomState(std::uint64_t state) { random_.restoreState(state); }

  [[nodiscard]] const PartnerState& state() const { return state_; }
  // The state to save: the one restored when the partner is standing in for a missing species.
  [[nodiscard]] PartnerState savedState() const;
  [[nodiscard]] const std::optional<PartnerStandIn>& standingInFor() const { return standIn_; }
  [[nodiscard]] const SpeciesCare& species() const { return *species_; }
  [[nodiscard]] bool alive() const { return state_.life.phase == LifePhase::Alive; }

  // Runs the care rules on the frames an advance of the clock crossed (clock.advance or
  // advanceFrames; not jumpTo, which the commands that skip time do themselves).
  void tick(const ruleset::GameClock& clock, const ruleset::ClockAdvance& advance,
            const CareContext& context);

  // The events since the last call.
  [[nodiscard]] std::vector<PartnerEvent> takeEvents();
  // The events since the last takeEvents, left in place: what the systems that run before the
  // routing look at.
  [[nodiscard]] const std::vector<PartnerEvent>& pendingEvents() const { return events_; }

  // Whether the partner refuses an offered item; a refusal readies a stronger scold.
  [[nodiscard]] bool refuses(const ItemOffer& offer);

  // Eats a food it did not refuse (item.c: handleFood, then partnerHandleFoodFeed); a meal that
  // ends the hunger sets the next one from the clock's time.
  void eat(const FoodEffect& food, const ruleset::GameClock& clock);

  // A medicine or a bandage (item.c: handleStatusItems, handleMedicineHealing); true if it cured a
  // sickness.
  bool cure(const CureEffect& cure);

  void scold();
  void praise();

  // Whether the partner is sleepy enough to be put to bed.
  [[nodiscard]] bool canSleep() const;

  // Sleeps until its wake hour: the clock jumps there and the night is accounted (partner.c:
  // partnerTickSleep, sleepRegen, handleSleeping). Emits Slept, and NewDay if midnight passed.
  void sleep(ruleset::GameClock& clock, const SleepContext& context);
  // A night cut short: takes back the part of its rest (HP, MP and tiredness) it did not sleep.
  void loseRest(std::int32_t hp, std::int32_t mp, std::int32_t tiredness);
  void regainRest(std::int32_t hp, std::int32_t mp, std::int32_t tiredness);

  // Goes at a toilet (handleToilet).
  void useToilet();

  // Whether a toilet cell sends the partner to the toilet (tamer.c: checkMapInteraction): it needs
  // it (condition 8) and no pile on the ground waits for its scene, which holds the player from its
  // first frame (partner.c: tickWildPoop sets the player's state 6).
  [[nodiscard]] bool goesToToilet() const;

  // The portable potty item (item.c: handlePortaPotty).
  void usePortableToilet();

  // Whether this species eats the poop it finds (tickPoopDetection).
  [[nodiscard]] bool eatsPoop() const;

  // Eats a poop pile of this size (handleEatingPoop).
  void eatPoop(std::int32_t pileSize);

  // A pile on the ground waits for its scene (partner state 7, CareContext::fieldScenes).
  [[nodiscard]] bool wildPoopDue() const { return state_.toilet.wildPoopDue; }

  // The scene's pile with its care effects (partner.c: tickWildPoop sub state 2: createPoopPile,
  // handleWildPoop). Does nothing if no pile waits.
  void leaveWildPile();

  // The scene's end (tickWildPoop sub state 3): the tamer level may drop.
  void finishWildPoop();

  // The player landed a fish while it watched (fish.c: PARTNER_PARA.fishCaught++).
  void countFishCaught() { ++state_.evolution.fishCaught; }

  // A battle the battle system settled ended: its care, injury, lives and minutes as it gives them,
  // with the partner's hourly accounting when the battle ends an hour (tamer.c: advanceBattleTime).
  // Its stats after the battle come in with setStats and addStatGains first.
  void applyBattle(const BattleConsequences& battle, ruleset::GameClock& clock);

  // A training session: its gains, and an hour passes with its own accounting.
  core::Result<TrainingResult> train(const TrainingRequest& request, ruleset::GameClock& clock);

  // A script's time skip (resting, waiting): the hours' effects on the care, before the session
  // moves the clock (partner_impl.c: skipHours).
  void skipHours(std::int32_t hours, const ruleset::GameClock& clock);
  // Co-op: a world midnight at `clock`'s time that the partner was ahead of (a training course's
  // hour already lived it) still starts its day, without the hour's accounting.
  void startWorldDay(const ruleset::GameClock& clock);

  // The partner entered a map: the area effects count from 0 (setupPartnerOnWarp).
  void enterMap();

  // The partner evolved into another species: its care starts again (evl.c:
  // initializeEvolvedPartner). The evolution system sets the stats and the counters it owns.
  core::Result<void> changeSpecies(std::string_view species, const ruleset::GameClock& clock);

  // Sets the stats as given, with no cap (a battle's HP and MP); raises go through addStatGains.
  void setStats(const PartnerStats& stats) { state_.stats = stats; }

  // Raises the stats by these gains (an evolution's, a battle's): each gain stops at
  // care.limits.stat_gain_max and each stat at its limit. Gives the gains after their cap.
  // Training, food and rebirth raise through it too.
  StatBlock addStatGains(const StatBlock& gains);

  // Changes the remaining lifetime (item.c: modifyLifetime; +96 hours on reaching ultimate without
  // an item).
  void addLifetime(std::int32_t hours);

  // The evolution counters the evolution system resets.
  void setEvolutionCounters(const EvolutionCounters& counters) { state_.evolution = counters; }

  // The weight an evolution gives the new form (evl.c: EVL_applyEvolution).
  void setWeight(std::int32_t weight) { state_.weight = weight; }

  // What the evolution system keeps on entering the virus form, and the virus bar starting again.
  void setVirusBackup(const VirusBackup& backup) { state_.virusBackup = backup; }
  void restartVirusBar() { state_.toilet.virusBar = 0; }

  // After the death: the partner is reborn as a baby (evolution.c: reincarnatePartner,
  // initializeReincarnatedPartner). A natural death passes on a part of the stats, as much as the
  // tamer's level. `egg` is the baby the egg box gave, by its place in life.rebirth.babies; it
  // counts only while the partner has lives left (dooa.c: DOOA_getSequenceState), and without it
  // the rebirth strategy picks.
  core::Result<void> rebirth(const ruleset::GameClock& clock, std::int32_t tamerLevel,
                             std::optional<std::size_t> egg = std::nullopt);
  // The lost life's scene ran on a partner counted dead with lives and lifetime left (a save or a
  // debug command made it so): it lives on, as the original's partner does once MURD_tick is over.
  // False when the partner stays as it was.
  bool surviveLostLife();

  // A story order changed the partner's numbers or conditions in place (script_interp.c:
  // scriptInstruction28to3F, scriptInstruction64to7E): the species stays and nothing else runs.
  void takeStoryChange(PartnerState changed);
  // After a story order changed a stat: the energy stops at the species' cap, and a hungry partner
  // whose energy reached the threshold is fed (script_interp.c: scriptUpdateEnergyBoundaries).
  void keepEnergyInBounds(const ruleset::GameClock& clock);

private:
  // One frame of the clock.
  struct FrameTime {
    std::int64_t frameOfDay = 0;
    std::int64_t day = 0;
    std::int32_t hour = 0;
    std::int32_t minute = 0;
  };

  [[nodiscard]] const CareRules& care() const { return rules_->care; }
  [[nodiscard]] const LifeRules& life() const { return rules_->life; }
  [[nodiscard]] const PartnerStrategies& strategies() const { return rules_->strategies; }
  [[nodiscard]] FrameTime frameAt(std::int64_t elapsedFrame) const;
  [[nodiscard]] static bool every(const FrameTime& time, std::int64_t frames);
  [[nodiscard]] bool everyMinutes(const FrameTime& time, std::int64_t minutes) const;
  [[nodiscard]] bool hourly(const FrameTime& time) const;
  [[nodiscard]] std::int64_t framesPerHour() const;
  [[nodiscard]] std::int32_t windowSteps(std::int32_t minutes) const;
  [[nodiscard]] std::int32_t awakeCutsPerHour() const;
  [[nodiscard]] const SleepPattern& sleepPattern() const;
  [[nodiscard]] bool young() const;
  [[nodiscard]] const SleepyPenalty& sleepyPenalty() const;
  [[nodiscard]] bool inProtectedHour(std::int32_t hour) const;
  [[nodiscard]] core::Result<const SpeciesCare*> findSpecies(std::string_view species) const;
  [[nodiscard]] std::optional<PartnerStandIn> standInFor(PartnerState& state,
                                                         std::string_view lastResort) const;
  void useClock(const ruleset::GameClock& clock) { clockRules_ = clock.rules(); }

  void emit(EventKind kind, std::int32_t value = 0);
  void setCondition(Condition condition, EventKind event);
  void changeMood(const MoodChange& change);
  void rollTamerLevel(std::int32_t percent, std::int32_t amount);
  void countCareMistake(CareMistakeCause cause);
  void clampBoundaries();
  void fallSick();
  void loseLife();
  void die(LifePhase phase);
  void spendLifetime(std::int32_t hours);
  void loseUnhappyLifetime();
  void cureInjury();
  void cureSickness();

  // The clock's own rules for a frame (clock.c: tickGameClock).
  void stepClock(const FrameTime& time);
  void startDay(const FrameTime& time);

  // The care rules of a frame (partner_impl.c: tickConditions, tickPoopingMechanic), in the
  // original's order.
  void stepCare(const FrameTime& time, const CareContext& context);
  void tickDeath(const FrameTime& time, const CareContext& context);
  void tickSleep(const FrameTime& time);
  void cutAwakeTime();
  void missSleep();
  void tickSickness(const FrameTime& time, const CareContext& context);
  void tickTiredness(const FrameTime& time, const CareContext& context);
  void tickHunger(const FrameTime& time);
  void closeHungerWindow(std::int32_t hour, std::int32_t minute);
  void tickSulking(const FrameTime& time);
  void loseStatsToSulking();
  void tickTimers();
  void tickUnhappyLifetime(const FrameTime& time);
  void tickVirusBar();
  void tickPoop(const FrameTime& time, const CareContext& context);
  void poopOnGround();
  void leavePoopPile();

  // Schedules (setSleepTimes, setFoodTimer, resetPartnerPara).
  void setSleepTimes(std::int32_t hour);
  void scheduleNextSleep();
  void setFoodTimer(std::int32_t hour, std::int32_t minute);
  [[nodiscard]] std::int32_t nextAdultMealHour(std::int32_t hour) const;
  void resetCare(std::int32_t hour, std::int32_t minute);

  // Sleep.
  void regenerateWhileAsleep(std::int32_t hour, std::int32_t minute, const SleepContext& context);
  [[nodiscard]] std::int32_t hoursUntilWake(std::int32_t hour) const;
  void wakeUp(std::int32_t hour, std::int32_t minute, std::int32_t hoursSlept);

  // Food and the toilet.
  void applyFood(const FoodEffect& food);
  void answerHunger(const FoodEffect& food, std::int32_t hour, std::int32_t minute);
  void rollFoodSickness(std::int32_t percent);
  void loseWeightAfterPoop();
  [[nodiscard]] std::int32_t poopLevelAfterGoing() const;

  // Battles, skipped time and training.
  // The minutes a battle takes, whether they end an hour and the lifetime hours that costs.
  struct BattleTime {
    std::int32_t minutes = 0;
    bool hourCrossed = false;
    std::int32_t lifetimeHours = 0;
  };
  void passBattleTime(ruleset::GameClock& clock, const BattleTime& time);
  void passHungerWindow(std::int32_t steps);
  // How many times a skip of hours from this hour checks the unhappiness (skipHours).
  [[nodiscard]] std::int32_t unhappyChecksWhileSkipping(std::int32_t hour,
                                                        std::int32_t hours) const;
  void passTrainingHour(const TrainingPlace& place, const TrainingCourse& course,
                        ruleset::GameClock& clock, bool sharedClock);
  void addDays(std::int64_t days, bool ages);

  // Starts the care of a species (initializePartner, initializeEvolvedPartner,
  // initializeReincarnatedPartner).
  void startCare(std::int32_t hour, std::int32_t minute);

  const PartnerRules* rules_;
  const SpeciesTable* table_;
  const SpeciesCare* species_ = nullptr;
  ruleset::ClockRules clockRules_;
  ruleset::Random random_;
  PartnerState state_;
  std::optional<PartnerStandIn> standIn_;
  std::vector<PartnerEvent> events_;
};

} // namespace dwe::game::partner
