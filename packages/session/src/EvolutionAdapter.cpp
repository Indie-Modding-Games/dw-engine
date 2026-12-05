#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <EvolutionRules.hpp>
#include <GameClock.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>
#include <SaveSections.hpp>
#include <SessionMessages.hpp>
#include <SpeciesExtra.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using game::partner::EventKind;

// The game frames a clock advance ran, for the natural check (partner_impl.c: tickConditions runs
// once a frame of the game clock).
game::evolution::CheckSpan checkSpanOf(const ruleset::GameClock& clock,
                                       const ruleset::ClockAdvance& advance) {
  const std::int64_t perHour =
      std::max<std::int64_t>(clock.rules().framesPerMinute * ruleset::MinutesPerHour, 1);
  return {.frames = advance.frames,
          .frameInHour = clock.frameOfDay() % perHour,
          .framesPerHour = perHour};
}

bool virusBarFullPending(const GameSession& session) {
  return std::ranges::any_of(session.partner().pendingEvents(),
                             [](const game::partner::PartnerEvent& event) {
                               return event.kind == EventKind::VirusBarFull;
                             });
}

} // namespace

EvolutionAdapter::EvolutionAdapter(EvolutionAdapterDesc desc)
    : catalog_(desc.files, std::move(desc.tables)), record_(catalog_, desc.story), hold_(catalog_),
      sources_(catalog_, desc.story), actions_(catalog_, record_, hold_, sources_) {}

ruleset::SectionChecks EvolutionAdapter::sectionChecks() const {
  return {{std::string{game::evolution::EvolutionSection}, game::evolution::checkEvolutionSection},
          {std::string{ruleset::SpeciesExtraSection}, ruleset::checkSpeciesExtraSection},
          {std::string{ruleset::MegaStepSection}, ruleset::checkSpeciesExtraSection},
          {std::string{ruleset::AllSpeciesSection}, game::evolution::checkAllSpeciesSection}};
}

core::Result<void> EvolutionAdapter::readRules(const ruleset::Ruleset& rules) {
  return catalog_.read(rules);
}

core::Result<void> EvolutionAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{EvolutionSaveName}, record_, game::save::MigrationChain{});
}

core::Result<void> EvolutionAdapter::startNewGame(GameSession& session) {
  // main.c: main marks the first partner as raised (setDigimonRaised); the item mark starts false.
  record_.reset();
  hold_.clear();
  const game::evolution::Evolution* evolution = catalog_.evolution();
  if (evolution == nullptr) {
    return core::fail(std::string{messages::EvolutionNotRead});
  }
  if (const auto species = evolution->tables().find(session.partner().state().species)) {
    record_.raise(*species);
  }
  catalog_.bindRandomizer(session.rules().randomizer());
  return {};
}

void EvolutionAdapter::afterLoad(GameSession& session) {
  hold_.clear();
  catalog_.bindRandomizer(session.rules().randomizer());
}

void EvolutionAdapter::tick(GameSession& session, const ruleset::ClockAdvance& advance) {
  const game::evolution::Evolution* evolution = catalog_.evolution();
  if (advance.frames <= 0 || evolution == nullptr || !session.partner().alive() ||
      hold_.blocksCheck()) {
    return;
  }
  // partner_impl.c: tickConditions returns before the evolution checks while the map's palette
  // fades between times of day (map.c: isInDaytimeTransition, 25 frames from the top of the hour
  // the fade starts at): an evolution due then waits for the fade to end.
  if (sources_.daytimeFading()) {
    core::logDebug("[port:field] isInDaytimeTransition (map.c): evolution check held by the "
                   "time-of-day fade");
    return;
  }
  const game::partner::PartnerState& partner = session.partner().state();
  // IS_SCRIPT_PAUSED: the check runs every frame, so a story script may be running.
  const auto inputs = sources_.inputsOf(session, sources_.scriptRunning());
  if (!inputs) {
    return;
  }
  // partner_impl.c: tickConditions checks the virus bar after the natural evolution and its target
  // wins: when the bar filled in this tick, the routed VirusBarFull evolves the partner and the
  // natural check waits.
  if (virusBarFullPending(session)) {
    return;
  }
  // partner_impl.c: tickConditions checks once a frame of the game clock.
  const game::evolution::EvolutionState& state = record_.synced();
  const game::evolution::NaturalCheck check = evolution->checkNatural(
      *inputs, state, checkSpanOf(session.clock(), advance), session.random());
  if (check.evolution) {
    if (!hold_.keep(*check.evolution)) {
      actions_.apply(session, *check.evolution);
    }
    return;
  }
  if (check.evolutionTimer == partner.evolution.hours) {
    return;
  }
  game::partner::EvolutionCounters counters = partner.evolution;
  counters.hours = check.evolutionTimer;
  session.partner().growth().setEvolutionCounters(counters);
}

void EvolutionAdapter::routePartnerEvent(GameSession& session,
                                         const game::partner::PartnerEvent& event) {
  const game::evolution::Evolution* evolution = catalog_.evolution();
  if (evolution == nullptr) {
    return;
  }
  switch (event.kind) {
  case EventKind::VirusBarFull:
    if (const auto inputs = sources_.inputsOf(session, NoScriptRunning)) {
      if (auto result = evolution->fillVirusBar(*inputs, record_.synced())) {
        actions_.apply(session, *result);
      }
    }
    break;
  case EventKind::Slept:
    hold_.resume();
    break;
  case EventKind::Reborn:
    hold_.clear();
    // evolution.c: reincarnatePartner marks the new baby as raised.
    if (const auto species = evolution->tables().find(session.partner().state().species)) {
      record_.raise(*species);
    }
    break;
  default:
    break;
  }
}

void EvolutionAdapter::afterWakeUp(GameSession& session) {
  hold_.resume();
  const game::evolution::Evolution* evolution = catalog_.evolution();
  if (evolution == nullptr) {
    return;
  }
  // partner.c: partnerTickSleep, handleSpecialEvolutions(2) once the player has control again.
  const auto inputs = sources_.inputsOf(session, NoScriptRunning);
  if (!inputs) {
    core::logDebug("[port:save] partnerTickSleep (partner.c:359): wake-up evolution not checked");
    return;
  }
  auto result = evolution->wakeUp(*inputs, record_.synced(), session.random());
  core::logDebug("[port:save] partnerTickSleep (partner.c:359): wake-up evolution {}",
                 result ? "taken" : "none");
  if (result) {
    actions_.apply(session, *result);
  }
}

void EvolutionAdapter::afterPraiseOrScold(GameSession& session, const PraiseOrScold& event) {
  const game::evolution::Evolution* evolution = catalog_.evolution();
  if (evolution == nullptr) {
    return;
  }
  const auto inputs = sources_.inputsOf(session, NoScriptRunning);
  if (!inputs) {
    return;
  }
  const game::evolution::PraiseScold praised{.scolded = event.scolded,
                                             .disciplineBefore = event.disciplineBefore,
                                             .happinessBefore = event.happinessBefore};
  if (auto result =
          evolution->praiseOrScold(*inputs, record_.synced(), praised, session.random())) {
    actions_.apply(session, *result);
  }
}

} // namespace dwe::session
