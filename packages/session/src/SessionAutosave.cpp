#include <CoreLog.hpp>
#include <SessionAutosave.hpp>
#include <SessionMessages.hpp>
#include <SessionParts.hpp>
#include <SessionSaves.hpp>

#include <utility>

namespace dwe::session {

namespace {

using game::save::AutosaveReason;
using messages::formatMessage;

} // namespace

SessionAutosave::SessionAutosave(SessionParts& parts) : parts_(&parts) {
  if (parts.desc.storage != nullptr) {
    requests_.emplace(game::save::AutosaveRules{});
  }
}

void SessionAutosave::requestAutosave(AutosaveReason reason) {
  if (requests_) {
    requests_->requestAutosave(reason);
  }
}

void SessionAutosave::setAutosaveEnabled(bool enabled) {
  if (requests_) {
    requests_->setEnabled(enabled);
  }
}

void SessionAutosave::setRules(const game::save::AutosaveRules& rules) {
  if (requests_) {
    requests_->setRules(rules);
  }
}

bool SessionAutosave::savesHeld() const {
  const SessionState& state = *parts_->state;
  if (state.field == nullptr) {
    return false;
  }
  const game::partner::Partner& partner = state.partner;
  return state.field->stage().holds().heldForCare() ||
         (partner.alive() && partner.state().stats.currentHp == 0);
}

bool SessionAutosave::savesWait() const {
  return savesHeld() && heldSeconds_ < SaveWaitLimitSeconds;
}

void SessionAutosave::advance(double realSeconds) {
  if (requests_) {
    requests_->advance(static_cast<float>(realSeconds));
  }
  if (!savesHeld()) {
    heldSeconds_ = 0.0;
    return;
  }
  const bool waited = heldSeconds_ < SaveWaitLimitSeconds;
  heldSeconds_ += realSeconds;
  if (waited && heldSeconds_ >= SaveWaitLimitSeconds) {
    core::logWarning("{}", formatMessage(messages::SaveWaitOver, SaveWaitLimitSeconds));
  }
}

std::optional<game::save::SlotId> SessionAutosave::slot() const {
  const SessionSaves& saves = *parts_->saves;
  const game::save::SaveSlots& slots = *saves.slots();
  if (const std::optional<game::save::SlotId>& home = saves.homeSlot()) {
    const game::save::SlotInfo info = slots.info(*home);
    const bool ours = info.state == game::save::SlotInfo::State::Empty ||
                      (info.state == game::save::SlotInfo::State::Saved && info.header &&
                       info.header->created == saves.playthroughStarted());
    if (ours) {
      return home;
    }
  }
  return slots.firstEmptySlot();
}

void SessionAutosave::writeRequested() {
  if (!requests_) {
    return;
  }
  // A dwe safety rule (savesWait): the request stays pending until the care scene or wake ends.
  if (savesWait()) {
    if (requests_->pending() && !std::exchange(waitLogged_, true)) {
      core::logDebug("{}", messages::AutosaveWaitsForCare);
    }
    return;
  }
  waitLogged_ = false;
  std::optional<std::vector<AutosaveReason>> reasons = requests_->takeRequest();
  if (!reasons || parts_->saves->slots() == nullptr || !parts_->state->playing) {
    return;
  }
  // The playthrough's own slot, so the autosave and the player's saves are one save
  // (apps/docs/architecture/save.md); the summary written names it.
  const std::optional<game::save::SlotId> target = slot();
  if (!target) {
    ++skipped_;
    core::logWarning("{}", messages::AutosaveNoFreeSlot);
    autosaved_ = Autosave{.slot = std::nullopt, .reasons = std::move(*reasons)};
    return;
  }
  if (auto written = parts_->saves->writeAutosave(*target, *reasons); !written) {
    core::logError("{}", formatMessage(messages::AutosaveFailed, written.error().message));
    return;
  }
  autosaved_ = Autosave{.slot = target, .reasons = std::move(*reasons)};
  core::logInfo("{}", formatMessage(messages::Autosaved, game::save::slotFileName(*target)));
}

} // namespace dwe::session
