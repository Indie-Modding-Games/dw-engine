#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <EvolutionRules.hpp>
#include <GameClock.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>
#include <SaveSections.hpp>
#include <SectionRules.hpp>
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

// An earned evolution (EarnedEvolutions) the trigger rolled: into its form as a script's would.
void evolveEarned(GameSession& session, EvolutionParts& parts, EarnedTrigger trigger) {
  const std::optional<std::string> target =
      parts.earned.target(trigger, session.partner().state().species,
                          session.partner().state().stats.base, session.random());
  if (!target) {
    return;
  }
  if (const core::Result<bool> evolved = parts.actions.evolveByScript(session, *target); !evolved) {
    core::logWarning("[evolution] earned evolution into {}: {}", *target, evolved.error().message);
  }
}

bool virusBarFullPending(const GameSession& session) {
  return std::ranges::any_of(session.partner().pendingEvents(),
                             [](const game::partner::PartnerEvent& event) {
                               return event.kind == EventKind::VirusBarFull;
                             });
}

// The evolution and what it reads of the partner while no script runs.
struct OutsideScript {
  const game::evolution::Evolution* evolution = nullptr;
  game::evolution::EvolutionInputs inputs;
};

// Nothing when the rules have no evolution or the partner's form is not in the tables.
std::optional<OutsideScript> outsideScript(const EvolutionParts& parts,
                                           const GameSession& session) {
  const game::evolution::Evolution* evolution = parts.catalog.evolution();
  if (evolution == nullptr) {
    return std::nullopt;
  }
  auto inputs = parts.sources.inputsOf(session, NoScriptRunning);
  if (!inputs) {
    return std::nullopt;
  }
  return OutsideScript{.evolution = evolution, .inputs = std::move(*inputs)};
}

} // namespace

EvolutionParts::EvolutionParts(EvolutionAdapterDesc desc)
    : catalog(desc.files, std::move(desc.tables)), record(catalog, desc.story), hold(catalog),
      sources(catalog, desc.story), actions(catalog, record, hold, sources) {}

EvolutionAdapter::EvolutionAdapter(EvolutionAdapterDesc desc)
    : SystemParts(std::in_place, std::move(desc)) {}

ruleset::SectionChecks EvolutionAdapter::sectionChecks() const {
  return {{std::string{game::evolution::EvolutionSection}, game::evolution::checkEvolutionSection},
          {std::string{ruleset::SpeciesExtraSection}, ruleset::checkSpeciesExtraSection},
          {std::string{ruleset::MegaStepSection}, ruleset::checkSpeciesExtraSection},
          {std::string{ruleset::AllSpeciesSection}, game::evolution::checkAllSpeciesSection},
          {std::string{EarnedEvolutionsSection}, checkWith(readEarnedEvolutions)}};
}

core::Result<void> EvolutionAdapter::readRules(const ruleset::Ruleset& rules) {
  if (auto read = parts().catalog.read(rules); !read) {
    return read;
  }
  return parts().earned.read(rules);
}

core::Result<void> EvolutionAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{EvolutionSaveName}, parts().record, game::save::MigrationChain{});
}

core::Result<void> EvolutionAdapter::startNewGame(GameSession& session) {
  // main.c: main marks the first partner as raised (setDigimonRaised); the item mark starts false.
  parts().record.reset();
  parts().hold.clear();
  const game::evolution::Evolution* evolution = parts().catalog.evolution();
  if (evolution == nullptr) {
    return core::fail(std::string{messages::EvolutionNotRead});
  }
  if (const auto species = evolution->tables().find(session.partner().state().species)) {
    parts().record.raise(*species);
  }
  parts().catalog.bindRandomizer(session.rules().randomizer());
  return {};
}

void EvolutionAdapter::afterLoad(GameSession& session) {
  parts().hold.clear();
  parts().catalog.bindRandomizer(session.rules().randomizer());
  parts().sources.teachWithoutTechniques(session);
}

void EvolutionAdapter::tick(GameSession& session, const ruleset::ClockAdvance& advance) {
  const game::evolution::Evolution* evolution = parts().catalog.evolution();
  if (advance.frames <= 0 || evolution == nullptr || !session.partner().alive() ||
      parts().hold.blocksCheck()) {
    return;
  }
  // partner_impl.c: tickConditions returns before the evolution checks while the map's palette
  // fades between times of day (map.c: isInDaytimeTransition, 25 frames from the top of the hour
  // the fade starts at): an evolution due then waits for the fade to end.
  if (parts().sources.daytimeFading()) {
    core::logDebug("[port:field] isInDaytimeTransition (map.c): evolution check held by the "
                   "time-of-day fade");
    return;
  }
  const game::partner::PartnerState& partner = session.partner().state();
  // IS_SCRIPT_PAUSED: the check runs every frame, so a story script may be running.
  const auto inputs = parts().sources.inputsOf(session, parts().sources.scriptRunning());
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
  const game::evolution::EvolutionState& state = parts().record.synced();
  const game::evolution::NaturalCheck check = evolution->checkNatural(
      *inputs, state, checkSpanOf(session.clock(), advance), session.random());
  if (check.evolution) {
    if (!parts().hold.keep(*check.evolution)) {
      parts().actions.apply(session, *check.evolution);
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
  const game::evolution::Evolution* evolution = parts().catalog.evolution();
  if (evolution == nullptr) {
    return;
  }
  switch (event.kind) {
  case EventKind::VirusBarFull:
    if (const auto inputs = parts().sources.inputsOf(session, NoScriptRunning)) {
      if (auto result = evolution->fillVirusBar(*inputs, parts().record.synced())) {
        parts().actions.apply(session, *result);
      }
    }
    break;
  case EventKind::Slept:
    parts().hold.resume();
    break;
  case EventKind::LostLife:
    evolveEarned(session, parts(), EarnedTrigger::LostLife);
    break;
  case EventKind::Reborn:
    parts().hold.clear();
    // evolution.c: reincarnatePartner marks the new baby as raised.
    if (const auto species = evolution->tables().find(session.partner().state().species)) {
      parts().record.raise(*species);
    }
    break;
  default:
    break;
  }
}

void EvolutionAdapter::afterWakeUp(GameSession& session) {
  parts().hold.resume();
  // partner.c: partnerTickSleep, handleSpecialEvolutions(2) once the player has control again.
  const std::optional<OutsideScript> check = outsideScript(parts(), session);
  if (!check) {
    if (parts().catalog.evolution() != nullptr) {
      core::logDebug("[port:save] partnerTickSleep (partner.c:359): wake-up evolution not checked");
    }
    return;
  }
  auto result = check->evolution->wakeUp(check->inputs, parts().record.synced(), session.random());
  core::logDebug("[port:save] partnerTickSleep (partner.c:359): wake-up evolution {}",
                 result ? "taken" : "none");
  if (result) {
    parts().actions.apply(session, *result);
  }
}

void EvolutionAdapter::afterPraiseOrScold(GameSession& session, const PraiseOrScold& event) {
  const std::optional<OutsideScript> check = outsideScript(parts(), session);
  if (!check) {
    return;
  }
  const game::evolution::PraiseScold praised{.scolded = event.scolded,
                                             .disciplineBefore = event.disciplineBefore,
                                             .happinessBefore = event.happinessBefore};
  if (auto result = check->evolution->praiseOrScold(check->inputs, parts().record.synced(), praised,
                                                    session.random())) {
    parts().actions.apply(session, *result);
  }
}

} // namespace dwe::session
