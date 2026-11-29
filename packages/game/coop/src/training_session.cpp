#include <dwe/game/coop/training_session.hpp>

#include <algorithm>
#include <format>
#include <limits>
#include <utility>

namespace dwe::game::coop {
namespace {

// The order a session goes through; a phase only moves forward.
int rankOf(TrainingPhase phase) {
  switch (phase) {
  case TrainingPhase::Requested:
    return 0;
  case TrainingPhase::Granted:
    return 1;
  case TrainingPhase::Running:
    return 2;
  case TrainingPhase::Awarding:
    return 3;
  case TrainingPhase::Releasing:
    return 4;
  case TrainingPhase::Idle:
  case TrainingPhase::Aborted:
    return 5;
  }
  return 5;
}

constexpr double Slack = 1.0e-6;

} // namespace

std::optional<double> phaseBound(const TrainingBounds& bounds, TrainingPhase phase) {
  switch (phase) {
  case TrainingPhase::Requested:
    return bounds.requested;
  case TrainingPhase::Granted:
    return bounds.granted;
  case TrainingPhase::Running:
    return bounds.running;
  case TrainingPhase::Awarding:
    return bounds.awarding;
  case TrainingPhase::Releasing:
    return bounds.releasing;
  case TrainingPhase::Idle:
  case TrainingPhase::Aborted:
    return std::nullopt;
  }
  return std::nullopt;
}

bool activePhase(TrainingPhase phase) {
  return phase == TrainingPhase::Granted || phase == TrainingPhase::Running ||
         phase == TrainingPhase::Awarding || phase == TrainingPhase::Releasing;
}

bool busyPhase(TrainingPhase phase) {
  return activePhase(phase);
}

std::int32_t leadWaitMinutes(std::int32_t leadMinutes) {
  return std::max(leadMinutes + TrainingCourseMinutes - TrainingLeadCapMinutes, 0);
}

TrainingHost::TrainingHost(TrainingBounds bounds) : bounds_(bounds) {}

const TrainingSeat& TrainingHost::seat(PlayerId player) const {
  return table_.seats.at(player);
}

bool TrainingHost::connected(PlayerId player) const {
  return validPlayer(player) && connected_.at(player);
}

bool TrainingHost::takeChanged() {
  return std::exchange(changed_, false);
}

std::optional<std::uint8_t> TrainingHost::freeSpot(std::string_view course) const {
  for (std::uint8_t spot = 0; spot < bounds_.spots; ++spot) {
    const bool held = std::ranges::any_of(table_.seats, [&](const TrainingSeat& other) {
      return activePhase(other.phase) && other.course == course && other.spot == spot;
    });
    if (!held) {
      return spot;
    }
  }
  return std::nullopt;
}

void TrainingHost::enter(PlayerId player, TrainingPhase phase, double now) {
  table_.seats.at(player).phase = phase;
  watch_.at(player).since = now;
  changed_ = true;
  ++table_.revision;
}

TrainingRelease TrainingHost::release(PlayerId player, TrainingEnd end) {
  TrainingSeat& seat = table_.seats.at(player);
  const TrainingRelease released{
      .player = player, .session = seat.session, .phase = seat.phase, .end = end};
  seat.phase = TrainingPhase::Idle;
  seat.course.clear();
  seat.spot = 0;
  seat.ended = end;
  changed_ = true;
  ++table_.revision;
  return released;
}

std::optional<TrainingAnswer> TrainingHost::ask(PlayerId from, const TrainingAsk& ask, double now) {
  if (!connected(from) || ask.session == 0) {
    return std::nullopt;
  }
  Watch& watch = watch_.at(from);
  if (ask.session < watch.lastSession) {
    return std::nullopt;
  }
  if (ask.session == watch.lastSession) {
    return watch.answer;
  }
  TrainingSeat& seat = table_.seats.at(from);
  if (activePhase(seat.phase)) {
    // A player's game asks only once its last course let go: the host missed that release.
    release(from, TrainingEnd::Replaced);
  }
  watch.lastSession = ask.session;
  seat.session = ask.session;
  seat.leadMinutes = ask.leadMinutes;
  TrainingAnswer answer{.player = from,
                        .session = ask.session,
                        .refusal = TrainingRefusal::None,
                        .spot = 0,
                        .waitMinutes = 0};
  if (leadWaitMinutes(ask.leadMinutes) > 0) {
    answer.refusal = TrainingRefusal::Exhausted;
    answer.waitMinutes = leadWaitMinutes(ask.leadMinutes);
  } else if (ask.course.empty()) {
    answer.refusal = TrainingRefusal::Busy;
  } else if (const std::optional<std::uint8_t> spot = freeSpot(ask.course)) {
    answer.spot = *spot;
    seat.course = ask.course;
    seat.spot = *spot;
    enter(from, TrainingPhase::Granted, now);
  } else {
    answer.refusal = TrainingRefusal::NoSpot;
  }
  if (answer.refusal != TrainingRefusal::None) {
    changed_ = true;
    ++table_.revision;
  }
  watch.answer = answer;
  return answer;
}

void TrainingHost::report(PlayerId from, const TrainingReport& report, double now) {
  if (!connected(from)) {
    return;
  }
  const Watch& watch = watch_.at(from);
  if (report.session < watch.lastSession) {
    return;
  }
  TrainingSeat& seat = table_.seats.at(from);
  if (seat.leadMinutes != report.leadMinutes || seat.asleep != report.asleep) {
    seat.leadMinutes = report.leadMinutes;
    seat.asleep = report.asleep;
    changed_ = true;
    ++table_.revision;
  }
  if (seat.session != report.session || !activePhase(seat.phase) ||
      rankOf(report.phase) <= rankOf(seat.phase)) {
    return;
  }
  const bool ended = rankOf(seat.phase) < rankOf(TrainingPhase::Awarding) &&
                     rankOf(report.phase) >= rankOf(TrainingPhase::Awarding);
  if (report.phase == TrainingPhase::Idle || report.phase == TrainingPhase::Aborted) {
    release(from,
            report.phase == TrainingPhase::Idle ? TrainingEnd::Released : TrainingEnd::Cancelled);
  } else {
    enter(from, report.phase, now);
  }
  if (ended) {
    noteEnding(from);
  }
}

void TrainingHost::noteEnding(PlayerId player) {
  endingDue_ = true;
  ender_ = player;
}

std::vector<TrainingRelease> TrainingHost::tick(double now) {
  std::vector<TrainingRelease> expired;
  for (PlayerId player = 0; player < MaxPlayers; ++player) {
    const TrainingSeat& seat = table_.seats.at(player);
    const std::optional<double> bound = phaseBound(bounds_, seat.phase);
    if (activePhase(seat.phase) && bound && now - watch_.at(player).since > *bound) {
      expired.push_back(release(player, TrainingEnd::Watchdog));
    }
  }
  return expired;
}

void TrainingHost::join(PlayerId player) {
  if (!validPlayer(player)) {
    return;
  }
  connected_.at(player) = true;
  watch_.at(player) = {};
  table_.seats.at(player) = {};
  changed_ = true;
  ++table_.revision;
}

std::optional<TrainingRelease> TrainingHost::leave(PlayerId player) {
  if (!validPlayer(player) || player == HostPlayerId) {
    return std::nullopt;
  }
  std::optional<TrainingRelease> released;
  if (activePhase(table_.seats.at(player).phase)) {
    released = release(player, TrainingEnd::LinkLost);
  }
  connected_.at(player) = false;
  watch_.at(player) = {};
  table_.seats.at(player) = {};
  table_.seats.at(player).ended = TrainingEnd::LinkLost;
  changed_ = true;
  ++table_.revision;
  return released;
}

std::optional<TrainingRelease> TrainingHost::interrupt(PlayerId player, TrainingEnd end) {
  if (!validPlayer(player) || !activePhase(table_.seats.at(player).phase)) {
    return std::nullopt;
  }
  return release(player, end);
}

std::int32_t TrainingHost::takeWorldJumpMinutes() {
  if (!std::exchange(endingDue_, false)) {
    return 0;
  }
  std::int32_t smallest = std::numeric_limits<std::int32_t>::max();
  for (PlayerId player = 0; player < MaxPlayers; ++player) {
    if (!connected_.at(player)) {
      continue;
    }
    const TrainingSeat& seat = table_.seats.at(player);
    const bool busy = player == ender_ || seat.asleep || seat.phase == TrainingPhase::Running ||
                      seat.phase == TrainingPhase::Awarding;
    if (!busy) {
      return 0;
    }
    smallest = std::min(smallest, seat.leadMinutes);
  }
  return smallest == std::numeric_limits<std::int32_t>::max() ? 0 : std::max(smallest, 0);
}

void TrainingHost::worldJumped(std::int32_t minutes) {
  if (minutes <= 0) {
    return;
  }
  for (TrainingSeat& seat : table_.seats) {
    seat.leadMinutes = std::max(seat.leadMinutes - minutes, 0);
  }
  changed_ = true;
  ++table_.revision;
}

std::string TrainingHost::broken(double now) const {
  for (PlayerId player = 0; player < MaxPlayers; ++player) {
    const TrainingSeat& seat = table_.seats.at(player);
    if (!connected_.at(player) && seat.phase != TrainingPhase::Idle) {
      return std::format("player {} left but holds phase {}", player, static_cast<int>(seat.phase));
    }
    if (seat.leadMinutes > TrainingLeadCapMinutes) {
      return std::format("player {} leads the world by {} minutes, past the cap", player,
                         seat.leadMinutes);
    }
    if (!activePhase(seat.phase)) {
      if (!seat.course.empty() || seat.spot != 0) {
        return std::format("player {} is idle but holds {} spot {}", player, seat.course,
                           seat.spot);
      }
      continue;
    }
    if (seat.course.empty() || seat.spot >= bounds_.spots) {
      return std::format("player {} trains without a course or spot", player);
    }
    if (const std::optional<double> bound = phaseBound(bounds_, seat.phase);
        bound && now - watch_.at(player).since > *bound + bounds_.resend + Slack) {
      return std::format("player {} stays in phase {} past its bound", player,
                         static_cast<int>(seat.phase));
    }
    for (PlayerId other = player + 1; other < MaxPlayers; ++other) {
      const TrainingSeat& them = table_.seats.at(other);
      if (activePhase(them.phase) && them.course == seat.course && them.spot == seat.spot) {
        return std::format("players {} and {} hold spot {} of {}", player, other, seat.spot,
                           seat.course);
      }
    }
  }
  return {};
}

TrainingClient::TrainingClient(PlayerId self, TrainingBounds bounds)
    : self_(self), bounds_(bounds) {}

void TrainingClient::want(std::string_view course, std::int32_t leadMinutes, double now) {
  if (gate_ != Gate::None || phase_ != TrainingPhase::Idle) {
    return;
  }
  setLead(leadMinutes);
  if (leadWaitMinutes(leadMinutes) > 0) {
    gate_ = Gate::Refused;
    refusal_ = TrainingRefusal::Exhausted;
    waitMinutes_ = leadWaitMinutes(leadMinutes);
    return;
  }
  ++session_;
  course_ = std::string{course.substr(0, MaxCourseText)};
  gate_ = Gate::Waiting;
  phase_ = TrainingPhase::Requested;
  refusal_ = TrainingRefusal::None;
  waitMinutes_ = 0;
  aborted_ = false;
  askedAt_ = now;
  sentAt_ = -std::numeric_limits<double>::infinity();
}

void TrainingClient::taken() {
  gate_ = Gate::None;
}

void TrainingClient::phase(TrainingPhase phase, double /*now*/) {
  if (phase == phase_) {
    return;
  }
  phase_ = phase;
  if (phase == TrainingPhase::Idle) {
    course_.clear();
  }
  sentAt_ = -std::numeric_limits<double>::infinity();
}

void TrainingClient::setLead(std::int32_t minutes) {
  lead_ = std::max(minutes, 0);
}

void TrainingClient::setAsleep(bool asleep) {
  asleep_ = asleep;
}

void TrainingClient::hear(const TrainingAnswer& answer, double /*now*/) {
  if (answer.player != self_ || answer.session != session_ || gate_ != Gate::Waiting) {
    return;
  }
  if (answer.refusal == TrainingRefusal::None) {
    gate_ = Gate::Go;
    spot_ = answer.spot;
    phase_ = TrainingPhase::Granted;
  } else {
    gate_ = Gate::Refused;
    refusal_ = answer.refusal;
    waitMinutes_ = answer.waitMinutes;
    phase_ = TrainingPhase::Idle;
    course_.clear();
  }
}

void TrainingClient::hear(const TrainingTable& table) {
  if (table.revision < table_.revision) {
    return;
  }
  table_ = table;
  const TrainingSeat& seat = table_.seats.at(self_);
  if (seat.session == session_ && seat.phase == TrainingPhase::Idle &&
      seat.ended != TrainingEnd::Released && activePhase(phase_)) {
    aborted_ = true;
  }
}

bool TrainingClient::takeAbort() {
  return std::exchange(aborted_, false);
}

bool TrainingClient::acknowledged() const {
  const TrainingSeat& seat = table_.seats.at(self_);
  if (seat.leadMinutes != lead_ || seat.asleep != asleep_) {
    return false;
  }
  const bool idle = phase_ == TrainingPhase::Idle || phase_ == TrainingPhase::Aborted;
  if (seat.session != session_) {
    return idle && seat.session < session_;
  }
  if (idle) {
    return seat.phase == TrainingPhase::Idle;
  }
  return seat.phase == phase_ || seat.phase == TrainingPhase::Idle;
}

std::vector<Message> TrainingClient::outbox(double now) {
  std::vector<Message> out;
  if (now - sentAt_ < bounds_.resend) {
    return out;
  }
  if (gate_ == Gate::Waiting) {
    out.emplace_back(
        TrainingAsk{.player = self_, .session = session_, .course = course_, .leadMinutes = lead_});
  } else if (phase_ != TrainingPhase::Requested && !acknowledged()) {
    out.emplace_back(TrainingReport{.player = self_,
                                    .session = session_,
                                    .phase = phase_,
                                    .leadMinutes = lead_,
                                    .asleep = asleep_});
  }
  if (!out.empty()) {
    sentAt_ = now;
  }
  return out;
}

void TrainingClient::tick(double now) {
  if (gate_ == Gate::Waiting && now - askedAt_ > bounds_.requested) {
    gate_ = Gate::Refused;
    refusal_ = TrainingRefusal::Busy;
    phase_ = TrainingPhase::Idle;
    course_.clear();
    sentAt_ = -std::numeric_limits<double>::infinity();
  }
}

void TrainingClient::reset() {
  const std::uint32_t session = session_;
  *this = TrainingClient{self_, bounds_};
  session_ = session;
}

} // namespace dwe::game::coop
