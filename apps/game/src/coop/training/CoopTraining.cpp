#include "coop/training/CoopTraining.hpp"

#include <CoreLog.hpp>

#include <cmath>
#include <cstdint>
#include <utility>
#include <variant>

namespace dwe::app {

namespace {

constexpr double Thousand = 1000.0;
// The host tells the table again this often, besides every change (a resync for anyone who missed
// one).
constexpr double TableEverySeconds = 2.0;
constexpr std::int32_t MinutesPerHour = 60;
constexpr std::int32_t LeadInHoursFrom = 45;
constexpr std::int32_t LeadNoticeFrom = 10;

CoopPeerLabel leadLabel(std::int32_t minutes) {
  if (minutes >= LeadInHoursFrom) {
    return {.name = {},
            .key = std::string{CoopLeadHoursText},
            .number = (minutes + (MinutesPerHour / 2)) / MinutesPerHour};
  }
  return {.name = {}, .key = std::string{CoopLeadMinutesText}, .number = minutes};
}

// A course id as the wire carries it (MaxCourseText at most).
std::string wireCourse(std::string_view course) {
  return std::string{course.substr(0, game::coop::MaxCourseText)};
}

void own(CoopTrainingState& s, game::coop::PlayerId self, std::string_view course) {
  if (!game::coop::validPlayer(self)) {
    return;
  }
  std::string now = wireCourse(course);
  if (!now.empty() && s.courses.at(self).empty() && !s.noticeShown) {
    s.noticeDue = true;
  }
  s.courses.at(self) = std::move(now);
}

// The stats box stands until the partner is back: the lead's notice would cover it.
bool awarding(game::coop::TrainingPhase phase) {
  return phase == game::coop::TrainingPhase::Awarding ||
         phase == game::coop::TrainingPhase::Releasing;
}

void followTraining(CoopTrainingState& s, const session::GameSession& session, bool asleep) {
  s.lead = session.world().lead().leadMinutes();
  s.client.setLead(s.lead);
  s.client.setAsleep(asleep);
  s.client.tick(s.now);
  if (s.lead == 0) {
    s.leadShown = 0;
    s.awardSeen = false;
  }
  if (!s.awardSeen || awarding(s.client.phase())) {
    return;
  }
  if (s.lead >= LeadNoticeFrom && s.leadShown == 0) {
    s.notice =
        CoopTrainingNotice{.text = std::string{CoopTrainingLeadText}, .label = leadLabel(s.lead)};
  }
  s.leadShown = s.lead;
  s.awardSeen = false;
}

void hostOwn(CoopTrainingState& s) {
  for (const game::coop::Message& message : s.client.outbox(s.now)) {
    if (const auto* ask = std::get_if<game::coop::TrainingAsk>(&message)) {
      if (const auto answer = s.host.ask(game::coop::HostPlayerId, *ask, s.now)) {
        s.client.hear(*answer, s.now);
      }
    } else if (const auto* report = std::get_if<game::coop::TrainingReport>(&message)) {
      s.host.report(game::coop::HostPlayerId, *report, s.now);
    }
  }
}

void tellTable(CoopTrainingState& s, std::span<const CoopBridgePeer> guests, bool always) {
  const bool changed = s.host.takeChanged();
  for (const CoopBridgePeer& guest : guests) {
    if (!changed && !always && s.tableTold.contains(guest.id)) {
      continue;
    }
    if (auto sent = guest.bridge->send(s.host.table()); sent) {
      s.tableTold.insert(guest.id);
    }
  }
  s.client.hear(s.host.table());
}

// A guest's asks, phases and course into the host's table. A guest speaks for its own partner only:
// the link's player, whatever it named.
void hearGuest(CoopTrainingState& s, const CoopBridgePeer& guest) {
  if (!s.host.connected(guest.id)) {
    s.host.join(guest.id);
    s.tableTold.erase(guest.id);
  }
  for (const game::coop::Message& message :
       guest.bridge->drain(game::coop::MessageFeature::Training)) {
    if (const auto* status = std::get_if<game::coop::TrainingStatus>(&message)) {
      s.courses.at(guest.id) = status->course;
    } else if (const auto* ask = std::get_if<game::coop::TrainingAsk>(&message)) {
      if (const auto answer = s.host.ask(guest.id, *ask, s.now)) {
        static_cast<void>(guest.bridge->send(*answer));
      }
    } else if (const auto* report = std::get_if<game::coop::TrainingReport>(&message)) {
      s.host.report(guest.id, *report, s.now);
    }
  }
}

// The watchdogs, and the world's jump when every player is busy as a session ends.
void watchSessions(CoopTrainingState& s, session::GameSession& session) {
  for (const game::coop::TrainingRelease& released : s.host.tick(s.now)) {
    core::logWarning("coop: training watchdog: player {} session {} stayed in phase {} too long; "
                     "it is released and its partner goes back to its player",
                     released.player, released.session, static_cast<int>(released.phase));
  }
  const std::int32_t jump = s.host.takeWorldJumpMinutes();
  if (jump <= 0) {
    return;
  }
  core::logInfo("coop: every player is busy as a session ends: the world's clock jumps {} "
                "minutes",
                jump);
  session.world().jumpWorld(jump);
  s.host.worldJumped(jump);
  if (s.notice && s.notice->text == CoopTrainingLeadText) {
    s.notice.reset();
  }
}

void tellClock(CoopTrainingState& s, const CoopBridgePeer& guest, const session::WorldTime& now,
               const game::weather::WeatherRoll& weather) {
  const game::coop::WorldClock clock{
      .elapsedFrames = now.elapsedFrames,
      .running = now.running,
      .speedThousandths = static_cast<std::uint32_t>(std::lround(now.speed * Thousand)),
      .weatherSeed = weather.seed,
      .seasonalWeather = weather.seasonal};
  if (auto sent = guest.bridge->send(clock); sent) {
    s.clockTold.insert(guest.id);
  } else {
    core::logWarning("coop: could not tell player {} the clock: {}", guest.id,
                     sent.error().message);
  }
}

// Each guest hears the others' trainings, the host's among them, as they change.
void tellCourses(CoopTrainingState& s, const CoopBridgePeer& guest) {
  std::array<std::string, game::coop::MaxPlayers>& told = s.told.at(guest.id);
  for (game::coop::PlayerId player = 0; player < game::coop::MaxPlayers; ++player) {
    if (player == guest.id || told.at(player) == s.courses.at(player)) {
      continue;
    }
    if (guest.bridge->send(
            game::coop::TrainingStatus{.player = player, .course = s.courses.at(player)})) {
      told.at(player) = s.courses.at(player);
    }
  }
}

} // namespace

void CoopTraining::hostTick(session::GameSession& session, std::string_view ownCourse,
                            std::span<const CoopBridgePeer> guests, double realSeconds,
                            bool asleep) {
  CoopTrainingState& s = state_;
  s.isHost = true;
  s.now += realSeconds;
  if (s.self != game::coop::HostPlayerId) {
    s.self = game::coop::HostPlayerId;
    s.client = game::coop::TrainingClient{s.self};
  }
  own(s, game::coop::HostPlayerId, ownCourse);
  for (const CoopBridgePeer& guest : guests) {
    hearGuest(s, guest);
  }
  followTraining(s, session, asleep);
  hostOwn(s);
  watchSessions(s, session);
  s.tableSince += realSeconds;
  const bool resync = s.tableSince >= TableEverySeconds;
  if (resync) {
    s.tableSince = 0.0;
  }
  tellTable(s, guests, resync);
  const session::WorldTime now = session.world().worldTime();
  const bool due = s.teller.due(now, realSeconds, session.clock().rules().framesPerSecond) ||
                   weather_.told != weather_.weather;
  weather_.told = weather_.weather;
  for (const CoopBridgePeer& guest : guests) {
    if (due || !s.clockTold.contains(guest.id)) {
      tellClock(s, guest, now, weather_.weather);
    }
    tellCourses(s, guest);
  }
}

void CoopTraining::guestTick(session::GameSession& session, std::string_view ownCourse,
                             game::coop::PlayerId self, CoopGameplayBridge& host,
                             double realSeconds, bool asleep) {
  CoopTrainingState& s = state_;
  s.isHost = false;
  s.now += realSeconds;
  if (self != s.self && game::coop::validPlayer(self)) {
    s.self = self;
    s.client = game::coop::TrainingClient{self};
  }
  for (const game::coop::Message& message : host.drain(game::coop::MessageFeature::Training)) {
    if (const auto* clock = std::get_if<game::coop::WorldClock>(&message)) {
      session.world().hearWorldClock(
          {.elapsedFrames = clock->elapsedFrames,
           .running = clock->running,
           .speed = static_cast<double>(clock->speedThousandths) / Thousand});
      weather_.heard = game::weather::WeatherRoll{.seed = clock->weatherSeed,
                                                  .seasonal = clock->seasonalWeather};
    } else if (const auto* status = std::get_if<game::coop::TrainingStatus>(&message);
               status != nullptr && status->player != self) {
      s.courses.at(status->player) = status->course;
    } else if (const auto* answer = std::get_if<game::coop::TrainingAnswer>(&message)) {
      s.client.hear(*answer, s.now);
    } else if (const auto* table = std::get_if<game::coop::TrainingTable>(&message)) {
      s.client.hear(*table);
    }
  }
  followTraining(s, session, asleep);
  for (const game::coop::Message& message : s.client.outbox(s.now)) {
    if (auto sent = host.send(message); !sent) {
      core::logWarning("coop: could not tell the host this player's training: {}",
                       sent.error().message);
    }
  }
  own(s, self, ownCourse);
  const std::string course = wireCourse(ownCourse);
  if (s.sentOnce && course == s.sent) {
    return;
  }
  if (auto sent = host.send(game::coop::TrainingStatus{.player = self, .course = course}); sent) {
    s.sent = course;
    s.sentOnce = true;
  }
}

const game::coop::TrainingTable& CoopTraining::table() const {
  return state_.isHost ? state_.host.table() : state_.client.table();
}

bool CoopTraining::training(game::coop::PlayerId id) const {
  return game::coop::validPlayer(id) && game::coop::busyPhase(table().seats.at(id).phase);
}

std::optional<CoopTrainingNotice> CoopTraining::takeNotice() {
  return std::exchange(state_.notice, std::nullopt);
}

void CoopTraining::want(std::string_view course) {
  if (state_.client.phase() != game::coop::TrainingPhase::Idle) {
    state_.client.phase(game::coop::TrainingPhase::Idle, state_.now);
  }
  state_.client.taken();
  state_.client.want(course, state_.lead, state_.now);
}

GymGate::Answer CoopTraining::answer() {
  switch (state_.client.gate()) {
  case game::coop::TrainingClient::Gate::Go:
    state_.client.taken();
    return Answer::Go;
  case game::coop::TrainingClient::Gate::Refused: {
    state_.client.taken();
    switch (state_.client.refusal()) {
    case game::coop::TrainingRefusal::Exhausted:
      state_.notice = CoopTrainingNotice{.text = std::string{CoopTrainingExhaustedText},
                                         .label = {.name = {},
                                                   .key = std::string{CoopLeadMinutesText},
                                                   .number = state_.client.waitMinutes()}};
      break;
    case game::coop::TrainingRefusal::NoSpot:
      state_.notice = CoopTrainingNotice{.text = std::string{CoopTrainingFullText}, .label = {}};
      break;
    default:
      state_.notice =
          CoopTrainingNotice{.text = std::string{CoopTrainingNoAnswerText}, .label = {}};
      break;
    }
    return Answer::Refused;
  }
  default:
    return Answer::Wait;
  }
}

void CoopTraining::phase(game::coop::TrainingPhase phase) {
  if (phase == game::coop::TrainingPhase::Awarding &&
      state_.client.phase() != game::coop::TrainingPhase::Awarding) {
    state_.awardSeen = true;
  }
  state_.client.phase(phase, state_.now);
}

bool CoopTraining::takeClockNotice() {
  if (!state_.noticeDue) {
    return false;
  }
  state_.noticeDue = false;
  state_.noticeShown = true;
  return true;
}

void CoopTraining::playerLeft(game::coop::PlayerId id) {
  if (!game::coop::validPlayer(id)) {
    return;
  }
  state_.courses.at(id).clear();
  state_.clockTold.erase(id);
  state_.told.at(id) = {};
  state_.tableTold.erase(id);
  if (const auto released = state_.host.leave(id)) {
    core::logInfo("coop: player {} left during its training session {}: it is released", id,
                  released->session);
  }
}

void CoopTraining::reset() {
  state_ = CoopTrainingState{};
}

} // namespace dwe::app
