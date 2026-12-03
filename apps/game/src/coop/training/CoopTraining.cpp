#include "coop/training/CoopTraining.hpp"

#include <dwe/core/log.hpp>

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

} // namespace

void CoopTraining::own(game::coop::PlayerId self, std::string_view course) {
  if (!game::coop::validPlayer(self)) {
    return;
  }
  std::string now = wireCourse(course);
  if (!now.empty() && courses_.at(self).empty() && !noticeShown_) {
    noticeDue_ = true;
  }
  courses_.at(self) = std::move(now);
}

void CoopTraining::follow(const session::GameSession& session, bool asleep) {
  lead_ = session.partnerLeadMinutes();
  client_.setLead(lead_);
  client_.setAsleep(asleep);
  client_.tick(now_);
  if (awardSeen_ && lead_ >= LeadNoticeFrom && leadShown_ == 0) {
    notice_ =
        CoopTrainingNotice{.text = std::string{CoopTrainingLeadText}, .label = leadLabel(lead_)};
  }
  if (awardSeen_ || lead_ == 0) {
    leadShown_ = lead_;
    awardSeen_ = false;
  }
}

void CoopTraining::hostOwn() {
  for (const game::coop::Message& message : client_.outbox(now_)) {
    if (const auto* ask = std::get_if<game::coop::TrainingAsk>(&message)) {
      if (const auto answer = host_.ask(game::coop::HostPlayerId, *ask, now_)) {
        client_.hear(*answer, now_);
      }
    } else if (const auto* report = std::get_if<game::coop::TrainingReport>(&message)) {
      host_.report(game::coop::HostPlayerId, *report, now_);
    }
  }
}

void CoopTraining::tellTable(std::span<const CoopTrainingPeer> guests, bool always) {
  const bool changed = host_.takeChanged();
  for (const CoopTrainingPeer& guest : guests) {
    if (!changed && !always && tableTold_.contains(guest.id)) {
      continue;
    }
    if (auto sent = guest.bridge->send(host_.table()); sent) {
      tableTold_.insert(guest.id);
    }
  }
  client_.hear(host_.table());
}

void CoopTraining::hostTick(session::GameSession& session, std::string_view ownCourse,
                            std::span<const CoopTrainingPeer> guests, double realSeconds,
                            bool asleep) {
  isHost_ = true;
  now_ += realSeconds;
  if (self_ != game::coop::HostPlayerId) {
    self_ = game::coop::HostPlayerId;
    client_ = game::coop::TrainingClient{self_};
  }
  own(game::coop::HostPlayerId, ownCourse);
  for (const CoopTrainingPeer& guest : guests) {
    if (!host_.connected(guest.id)) {
      host_.join(guest.id);
      tableTold_.erase(guest.id);
    }
    for (const game::coop::Message& message : guest.bridge->takeTrainingMessages()) {
      // A guest speaks for its own partner only: the link's player, whatever it named.
      if (const auto* status = std::get_if<game::coop::TrainingStatus>(&message)) {
        courses_.at(guest.id) = status->course;
      } else if (const auto* ask = std::get_if<game::coop::TrainingAsk>(&message)) {
        if (const auto answer = host_.ask(guest.id, *ask, now_)) {
          static_cast<void>(guest.bridge->send(*answer));
        }
      } else if (const auto* report = std::get_if<game::coop::TrainingReport>(&message)) {
        host_.report(guest.id, *report, now_);
      }
    }
  }
  follow(session, asleep);
  hostOwn();
  for (const game::coop::TrainingRelease& released : host_.tick(now_)) {
    core::logWarning("coop: training watchdog: player {} session {} stayed in phase {} too long; "
                     "it is released and its partner goes back to its player",
                     released.player, released.session, static_cast<int>(released.phase));
  }
  if (const std::int32_t jump = host_.takeWorldJumpMinutes(); jump > 0) {
    core::logInfo("coop: every player is busy as a session ends: the world's clock jumps {} "
                  "minutes",
                  jump);
    session.jumpWorld(jump);
    host_.worldJumped(jump);
    if (notice_ && notice_->text == CoopTrainingLeadText) {
      notice_.reset();
    }
  }
  tableSince_ += realSeconds;
  const bool resync = tableSince_ >= TableEverySeconds;
  if (resync) {
    tableSince_ = 0.0;
  }
  tellTable(guests, resync);
  const session::WorldTime now = session.worldTime();
  const bool due = teller_.due(now, realSeconds, session.clock().rules().framesPerSecond) ||
                   toldWeather_ != weather_;
  toldWeather_ = weather_;
  for (const CoopTrainingPeer& guest : guests) {
    if (due || !clockTold_.contains(guest.id)) {
      const game::coop::WorldClock clock{
          .elapsedFrames = now.elapsedFrames,
          .running = now.running,
          .speedThousandths = static_cast<std::uint32_t>(std::lround(now.speed * Thousand)),
          .weatherSeed = weather_.seed,
          .seasonalWeather = weather_.seasonal};
      if (auto sent = guest.bridge->send(clock); sent) {
        clockTold_.insert(guest.id);
      } else {
        core::logWarning("coop: could not tell player {} the clock: {}", guest.id,
                         sent.error().message);
      }
    }
    // Each guest hears the others' trainings, the host's among them, as they change.
    std::array<std::string, game::coop::MaxPlayers>& told = told_.at(guest.id);
    for (game::coop::PlayerId player = 0; player < game::coop::MaxPlayers; ++player) {
      if (player == guest.id || told.at(player) == courses_.at(player)) {
        continue;
      }
      if (guest.bridge->send(
              game::coop::TrainingStatus{.player = player, .course = courses_.at(player)})) {
        told.at(player) = courses_.at(player);
      }
    }
  }
}

void CoopTraining::guestTick(session::GameSession& session, std::string_view ownCourse,
                             game::coop::PlayerId self, CoopGameplayBridge& host,
                             double realSeconds, bool asleep) {
  isHost_ = false;
  now_ += realSeconds;
  if (self != self_ && game::coop::validPlayer(self)) {
    self_ = self;
    client_ = game::coop::TrainingClient{self};
  }
  for (const game::coop::Message& message : host.takeTrainingMessages()) {
    if (const auto* clock = std::get_if<game::coop::WorldClock>(&message)) {
      session.hearWorldClock({.elapsedFrames = clock->elapsedFrames,
                              .running = clock->running,
                              .speed = static_cast<double>(clock->speedThousandths) / Thousand});
      heardWeather_ = game::weather::WeatherRoll{.seed = clock->weatherSeed,
                                                 .seasonal = clock->seasonalWeather};
    } else if (const auto* status = std::get_if<game::coop::TrainingStatus>(&message);
               status != nullptr && status->player != self) {
      courses_.at(status->player) = status->course;
    } else if (const auto* answer = std::get_if<game::coop::TrainingAnswer>(&message)) {
      client_.hear(*answer, now_);
    } else if (const auto* table = std::get_if<game::coop::TrainingTable>(&message)) {
      client_.hear(*table);
    }
  }
  follow(session, asleep);
  for (const game::coop::Message& message : client_.outbox(now_)) {
    if (auto sent = host.send(message); !sent) {
      core::logWarning("coop: could not tell the host this player's training: {}",
                       sent.error().message);
    }
  }
  own(self, ownCourse);
  const std::string course = wireCourse(ownCourse);
  if (sentOnce_ && course == sent_) {
    return;
  }
  if (auto sent = host.send(game::coop::TrainingStatus{.player = self, .course = course}); sent) {
    sent_ = course;
    sentOnce_ = true;
  }
}

const game::coop::TrainingTable& CoopTraining::table() const {
  return isHost_ ? host_.table() : client_.table();
}

bool CoopTraining::training(game::coop::PlayerId id) const {
  return game::coop::validPlayer(id) && game::coop::busyPhase(table().seats.at(id).phase);
}

std::optional<CoopTrainingNotice> CoopTraining::takeNotice() {
  return std::exchange(notice_, std::nullopt);
}

void CoopTraining::want(std::string_view course) {
  if (client_.phase() != game::coop::TrainingPhase::Idle) {
    client_.phase(game::coop::TrainingPhase::Idle, now_);
  }
  client_.taken();
  client_.want(course, lead_, now_);
}

GymGate::Answer CoopTraining::answer() {
  switch (client_.gate()) {
  case game::coop::TrainingClient::Gate::Go:
    client_.taken();
    return Answer::Go;
  case game::coop::TrainingClient::Gate::Refused: {
    client_.taken();
    switch (client_.refusal()) {
    case game::coop::TrainingRefusal::Exhausted:
      notice_ = CoopTrainingNotice{.text = std::string{CoopTrainingExhaustedText},
                                   .label = {.name = {},
                                             .key = std::string{CoopLeadMinutesText},
                                             .number = client_.waitMinutes()}};
      break;
    case game::coop::TrainingRefusal::NoSpot:
      notice_ = CoopTrainingNotice{.text = std::string{CoopTrainingFullText}, .label = {}};
      break;
    default:
      notice_ = CoopTrainingNotice{.text = std::string{CoopTrainingNoAnswerText}, .label = {}};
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
      client_.phase() != game::coop::TrainingPhase::Awarding) {
    awardSeen_ = true;
  }
  client_.phase(phase, now_);
}

bool CoopTraining::takeClockNotice() {
  if (!noticeDue_) {
    return false;
  }
  noticeDue_ = false;
  noticeShown_ = true;
  return true;
}

void CoopTraining::playerLeft(game::coop::PlayerId id) {
  if (!game::coop::validPlayer(id)) {
    return;
  }
  courses_.at(id).clear();
  clockTold_.erase(id);
  told_.at(id) = {};
  tableTold_.erase(id);
  if (const auto released = host_.leave(id)) {
    core::logInfo("coop: player {} left during its training session {}: it is released", id,
                  released->session);
  }
}

void CoopTraining::reset() {
  teller_ = {};
  clockTold_.clear();
  courses_ = {};
  told_ = {};
  sent_.clear();
  sentOnce_ = false;
  noticeShown_ = false;
  noticeDue_ = false;
  host_ = game::coop::TrainingHost{};
  self_ = game::coop::HostPlayerId;
  client_ = game::coop::TrainingClient{self_};
  tableTold_.clear();
  now_ = 0.0;
  tableSince_ = 0.0;
  isHost_ = true;
  lead_ = 0;
  leadShown_ = 0;
  awardSeen_ = false;
  notice_.reset();
}

} // namespace dwe::app
