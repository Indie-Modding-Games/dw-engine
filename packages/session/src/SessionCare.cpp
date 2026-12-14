#include <CoreLog.hpp>
#include <NeedDeadlines.hpp>
#include <SessionAutosave.hpp>
#include <SessionCare.hpp>
#include <SessionField.hpp>
#include <SessionMessages.hpp>
#include <SessionParts.hpp>
#include <SessionPerks.hpp>
#include <SessionProgress.hpp>

#include <algorithm>
#include <utility>

namespace dwe::session {

namespace {

using game::partner::EventKind;
using game::partner::PartnerEvent;
using game::save::AutosaveReason;

PraiseOrScold praiseOrScold(const SessionParts& parts, bool scolded) {
  const game::partner::MoodState& mood = parts.state->partner.state().mood;
  return {
      .scolded = scolded, .disciplineBefore = mood.discipline, .happinessBefore = mood.happiness};
}

void tellNewDay(SessionParts& parts) {
  parts.autosave->requestAutosave(AutosaveReason::NewDay);
  const ruleset::GameTime time = parts.state->clock.time();
  parts.hooks.newDay(time.year, time.day);
}

void route(SessionParts& parts, const PartnerEvent& event, bool rebirthByStory) {
  switch (event.kind) {
  case EventKind::Slept:
    parts.autosave->requestAutosave(AutosaveReason::PartnerSleep);
    break;
  case EventKind::NewDay:
    tellNewDay(parts);
    break;
  case EventKind::TamerLevelChanged:
    parts.progress->changeTamerLevel(event.value);
    break;
  case EventKind::Died:
    if (rebirthByStory) {
      core::logDebug("[port:death] tickDeathCondition (partner_impl.c:1918): the story plays the "
                     "death and asks for the rebirth");
    } else {
      parts.care->rebirthPartner();
    }
    break;
  default:
    break;
  }
}

void tellPraiseOrScold(SessionParts& parts, const PraiseOrScold& event) {
  for (const std::unique_ptr<SessionSystem>& system : parts.desc.systems) {
    system->afterPraiseOrScold(*parts.owner, event);
  }
}

} // namespace

SessionCare::SessionCare(SessionParts& parts) : parts_(&parts) {}

bool SessionCare::refuses(const game::partner::ItemOffer& offer) {
  const bool refused = parts_->state->partner.hunger().refuses(offer);
  afterCommand();
  return refused;
}

void SessionCare::feed(const game::partner::FoodEffect& food) {
  parts_->state->partner.hunger().eat(food, parts_->state->clock);
  afterCommand();
}

bool SessionCare::cure(const game::partner::CureEffect& cure) {
  const bool cured = parts_->state->partner.health().cure(cure);
  afterCommand();
  return cured;
}

void SessionCare::scold() {
  if (!parts_->state->partner.mood().takesPraise()) {
    return;
  }
  const PraiseOrScold event = praiseOrScold(*parts_, true);
  parts_->state->partner.mood().scold();
  tellPraiseOrScold(*parts_, event);
  afterCommand();
}

void SessionCare::praise() {
  if (!parts_->state->partner.mood().takesPraise()) {
    return;
  }
  const PraiseOrScold event = praiseOrScold(*parts_, false);
  parts_->state->partner.mood().praise();
  tellPraiseOrScold(*parts_, event);
  afterCommand();
}

void SessionCare::useToilet() {
  parts_->state->partner.toilet().useToilet();
  afterCommand();
}

void SessionCare::eatPoop(std::int32_t pileSize) {
  parts_->state->partner.toilet().eatPoop(pileSize);
  afterCommand();
}

void SessionCare::leaveWildPile() {
  parts_->state->partner.toilet().leaveWildPile();
  afterCommand();
}

void SessionCare::finishWildPoop() {
  parts_->state->partner.toilet().finishWildPoop();
  afterCommand();
}

void SessionCare::afterCommand() {
  routeEvents();
  parts_->autosave->writeRequested();
}

PartnerView SessionCare::partnerView() const {
  const SessionState& state = *parts_->state;
  PartnerView view = viewOf(state.partner, state.partnerRules.care);
  view.nickname = parts_->progress->names().partner;
  view.area = parts_->field->areaResponse();
  view.needDeadlines =
      game::partner::needDeadlinesOf(state.partner.state(), state.partnerRules.care, state.clock);
  return view;
}

std::vector<PartnerEvent> SessionCare::takePartnerEvents() {
  return std::exchange(events_, {});
}

void SessionCare::routeEvents() {
  SessionState& state = *parts_->state;
  if (!state.playing) {
    return;
  }
  // Routing can cause more events (a death's rebirth): they are routed in turn.
  for (std::vector<PartnerEvent> events = state.partner.takeEvents(); !events.empty();
       events = state.partner.takeEvents()) {
    for (const PartnerEvent& event : events) {
      route(*parts_, event, rebirthByStory_);
      for (const std::unique_ptr<SessionSystem>& system : parts_->desc.systems) {
        system->routePartnerEvent(*parts_->owner, event);
      }
      events_.push_back(event);
    }
  }
}

void SessionCare::rebirthPartner(std::optional<std::size_t> egg) {
  SessionState& state = *parts_->state;
  if (auto reborn = state.partner.lineage().rebirth(state.clock, state.tamer.level, egg); !reborn) {
    core::logError("{}", messages::formatMessage(messages::RebirthFailed, reborn.error().message));
    return;
  }
  parts_->perks->afterRebirth();
  state.tamer.raised = std::min(state.tamer.raised + 1, MaxRaisedCount);
  parts_->autosave->requestAutosave(AutosaveReason::PartnerReborn);
}

} // namespace dwe::session
