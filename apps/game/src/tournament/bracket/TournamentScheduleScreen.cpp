#include "tournament/bracket/TournamentScheduleScreen.hpp"

#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <GameSession.hpp>
#include <InputState.hpp>
#include <StoryPorts.hpp>
#include <StoryScenes.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <string>
#include <variant>

#include "story/scenes/StorySceneWait.hpp"

namespace dwe::app {

namespace {

// The choice's two options (showMapheadSelection(4, 0xfd, 2, ...)): enter, or not.
constexpr std::size_t ChoiceOptions = 2;
constexpr std::size_t DontEnter = 1;

void playScheduleSound(const TournamentScheduleScreenDesc& desc, std::int32_t sound) {
  game::story::SoundPort* port = desc.session != nullptr ? desc.session->audio().sound() : nullptr;
  if (port != nullptr) {
    port->playSound(desc.tournament->tables().scheduleRules()->soundSlot, sound);
  }
}

} // namespace

bool TournamentScheduleScreen::take(const session::StoryScreenRequest& request,
                                    const FieldFeature& scene) {
  if (request.screen != session::StoryScreen::TournamentSchedule) {
    return false;
  }
  state_.waiting = request.waits;
  // setupBoxOrigin and showMapHeadTextbox read the receptionist from variable 254: the map's NPC
  // with that script id, by its species.
  state_.owner.clear();
  for (const auto& npc : scene.queries().map().npcs) {
    if (npc.scriptId == request.first && npc.digimon) {
      state_.owner = *npc.digimon;
    }
  }
  session::TournamentAdapter* tournament = desc_.tournament;
  if (tournament == nullptr || desc_.session == nullptr ||
      tournament->tables().scheduleRules() == nullptr) {
    core::logWarning("[port:tournament] initTournamentSchedule (dget.c:664): no registration "
                     "rules; the routine ends at once");
    return true;
  }
  // State 0: a partner registered already ends the routine at once.
  if (tournament->registration().registered()) {
    core::logDebug("[port:tournament] initTournamentSchedule (dget.c:673): registered already");
    return true;
  }
  auto opened = tournament->registration().openSchedule(*desc_.session);
  if (!opened) {
    core::logWarning("[port:tournament] initTournamentSchedule (dget.c:679): {}; the routine "
                     "ends at once",
                     opened.error().message);
    return true;
  }
  state_.schedule = *opened;
  // buildScheduleEntries: the cursor starts on today's first row.
  state_.column = 0;
  state_.row = 0;
  state_.phase = SchedulePhase::Schedule;
  desc_.ui->show(TournamentScheduleDocument, true);
  return true;
}

void TournamentScheduleScreen::press(const input::InputState& input) {
  if (!input.wasPressed("pause") || cupList_.shown()) {
    return;
  }
  // tickTournamentSchedule: Start shows the cup under the cursor (initTournamentInfo(0));
  // tickTournamentInfo: Start closes it again.
  if (state_.phase == SchedulePhase::Schedule) {
    if (state_.cell()) {
      state_.phase = SchedulePhase::Peek;
    } else {
      playScheduleSound(desc_, desc_.tournament->tables().scheduleRules()->refuseSound);
    }
  } else if (state_.phase == SchedulePhase::Peek) {
    state_.phase = SchedulePhase::Schedule;
  }
}

void TournamentScheduleScreen::act(std::string_view action) {
  if (cupList_.shown()) {
    return;
  }
  switch (state_.phase) {
  case SchedulePhase::Closed:
    return;
  case SchedulePhase::Schedule:
    actInSchedule(action);
    return;
  case SchedulePhase::Peek:
    // tickTournamentInfo: Start, confirm or cancel close the cup's box.
    if (action == "confirm" || action == "cancel") {
      state_.phase = SchedulePhase::Schedule;
    }
    return;
  case SchedulePhase::Question:
    // State 3's box waits for confirm, then state 4 asks.
    if (action == "confirm") {
      state_.choice = 0;
      state_.phase = SchedulePhase::Choice;
    }
    return;
  case SchedulePhase::Choice:
    if (action == "up" || action == "down") {
      state_.choice = (state_.choice + 1) % ChoiceOptions;
    } else if (action == "confirm") {
      answer(state_.choice);
    } else if (action == "cancel") {
      // Assumed: cancel takes the last option, as the story's selections do.
      answer(DontEnter);
    }
    return;
  }
}

void TournamentScheduleScreen::actInSchedule(std::string_view action) {
  const auto wrap = [](std::size_t at, std::size_t count, bool forward) {
    return forward ? (at + 1) % count : (at + count - 1) % count;
  };
  if (action == "cancel") {
    // State 3 with no cup picked: the routine ends.
    core::logDebug("[port:tournament] tickTournamentSchedule (dget.c:478): closed with no cup");
    close();
  } else if (action == "confirm") {
    if (state_.cell() && state_.cell()->enterable()) {
      pick();
    } else {
      playScheduleSound(desc_, desc_.tournament->tables().scheduleRules()->refuseSound);
    }
  } else if (action == "left" || action == "right") {
    state_.column = wrap(state_.column, game::tournament::ScheduleDays, action == "right");
  } else if (action == "up" || action == "down") {
    state_.row = wrap(state_.row, game::tournament::ScheduleRows, action == "down");
  } else if (action == "tab_next" && cupList_.offered()) {
    cupList_.open();
    desc_.ui->hide(TournamentScheduleDocument);
  }
}

void TournamentScheduleScreen::enterCup(const ui::UiValue& value) {
  const auto* cup = std::get_if<std::string>(&value);
  if (cup == nullptr || state_.phase != SchedulePhase::Schedule || !cupList_.shown()) {
    return;
  }
  if (cupList_.pick(*cup) != game::collections::CupRefusal::None) {
    playScheduleSound(desc_, desc_.tournament->tables().scheduleRules()->refuseSound);
    return;
  }
  entry_ = CupEntryRequest{.cup = *cup,
                           .storyWaits = std::exchange(state_.waiting, false),
                           .curling = cupList_.curling(*cup)};
  close();
}

// tickTournamentSchedule: the cup goes to variable 3; state 3 closes the schedule, shows the cup's
// text at the top and asks, the overlevel question when the partner is too strong for it.
void TournamentScheduleScreen::pick() {
  session::TournamentAdapter& tournament = *desc_.tournament;
  state_.cup = state_.cell()->cup;
  state_.overlevel = state_.cell()->overlevel;
  if (auto chosen = tournament.registration().chooseCup(state_.cup); !chosen) {
    core::logWarning("[port:tournament] tickTournamentSchedule (dget.c:489): {}",
                     chosen.error().message);
  }
  if (auto marked = tournament.registration().markOverlevel(state_.overlevel); !marked) {
    core::logWarning("[port:tournament] initTournamentSchedule (dget.c:705): {}",
                     marked.error().message);
  }
  core::logDebug("[port:tournament] tickTournamentSchedule (dget.c:489): cup {} on day column {}{}",
                 state_.cup, state_.column, state_.overlevel ? ", overlevel" : "");
  state_.phase = SchedulePhase::Question;
}

// States 5 and 6: entered, or not.
void TournamentScheduleScreen::answer(std::size_t option) {
  if (option != DontEnter) {
    if (auto entered = desc_.tournament->registration().enter(*desc_.session, state_.column);
        !entered) {
      core::logWarning("[port:tournament] initTournamentSchedule (dget.c:722): {}",
                       entered.error().message);
    }
  }
  close();
}

void TournamentScheduleScreen::close() {
  state_.phase = SchedulePhase::Closed;
  publishSchedule(desc_, state_);
  desc_.ui->hide(TournamentScheduleDocument);
}

void TournamentScheduleScreen::update(session::StoryScenes& scenes) {
  if (state_.phase != SchedulePhase::Closed) {
    if (!cupList_.shown() && !desc_.ui->isVisible(TournamentScheduleDocument)) {
      desc_.ui->show(TournamentScheduleDocument, true);
    }
    publishSchedule(desc_, state_);
    return;
  }
  releaseWaitingScene(state_.waiting, scenes);
}

} // namespace dwe::app
