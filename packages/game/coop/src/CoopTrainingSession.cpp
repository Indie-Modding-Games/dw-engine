#include <CoopTrainingSession.hpp>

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

bool TrainingHost::connected(PlayerId player) const {
  return validPlayer(player) && connected_.at(player);
}

std::optional<std::uint8_t> TrainingHost::freeSpot(std::string_view course) const {
  for (std::uint8_t spot = 0; spot < bounds_.spots; ++spot) {
    const bool held = std::ranges::any_of(table().seats, [&](const TrainingSeat& other) {
      return activePhase(other.phase) && other.course == course && other.spot == spot;
    });
    if (!held) {
      return spot;
    }
  }
  return std::nullopt;
}

void TrainingHost::enter(PlayerId player, TrainingPhase phase, double now) {
  seatOf(player).phase = phase;
  watch_.at(player).since = now;
  touch();
}

TrainingRelease TrainingHost::release(PlayerId player, TrainingEnd end) {
  TrainingSeat& seat = seatOf(player);
  const TrainingRelease released{
      .player = player, .session = seat.session, .phase = seat.phase, .end = end};
  seat.phase = TrainingPhase::Idle;
  seat.course.clear();
  seat.spot = 0;
  seat.ended = end;
  touch();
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
  TrainingSeat& seat = seatOf(from);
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
    touch();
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
  TrainingSeat& seat = seatOf(from);
  if (seat.leadMinutes != report.leadMinutes || seat.asleep != report.asleep) {
    seat.leadMinutes = report.leadMinutes;
    seat.asleep = report.asleep;
    touch();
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
    endingDue_ = true;
    ender_ = from;
  }
}

std::vector<TrainingRelease> TrainingHost::tick(double now) {
  std::vector<TrainingRelease> expired;
  for (PlayerId player = 0; player < MaxPlayers; ++player) {
    const TrainingSeat& seat = seatOf(player);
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
  seatOf(player) = {};
  touch();
}

std::optional<TrainingRelease> TrainingHost::leave(PlayerId player) {
  if (!validPlayer(player) || player == HostPlayerId) {
    return std::nullopt;
  }
  std::optional<TrainingRelease> released;
  if (activePhase(seatOf(player).phase)) {
    released = release(player, TrainingEnd::LinkLost);
  }
  connected_.at(player) = false;
  watch_.at(player) = {};
  seatOf(player) = {};
  seatOf(player).ended = TrainingEnd::LinkLost;
  touch();
  return released;
}

std::optional<TrainingRelease> TrainingHost::interrupt(PlayerId player, TrainingEnd end) {
  if (!validPlayer(player) || !activePhase(seatOf(player).phase)) {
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
    const TrainingSeat& seat = table().seats.at(player);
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
  for (TrainingSeat& seat : board().seats) {
    seat.leadMinutes = std::max(seat.leadMinutes - minutes, 0);
  }
  touch();
}

std::string TrainingHost::broken(double now) const {
  for (PlayerId player = 0; player < MaxPlayers; ++player) {
    const TrainingSeat& seat = table().seats.at(player);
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
      const TrainingSeat& them = table().seats.at(other);
      if (activePhase(them.phase) && them.course == seat.course && them.spot == seat.spot) {
        return std::format("players {} and {} hold spot {} of {}", player, other, seat.spot,
                           seat.course);
      }
    }
  }
  return {};
}

TrainingClient::TrainingClient(PlayerId self, TrainingBounds bounds)
    : TrainingWord{self}, bounds_(bounds) {}

void TrainingClient::want(std::string_view course, std::int32_t leadMinutes, double now) {
  if (gate() != Gate::None || phase() != TrainingPhase::Idle) {
    return;
  }
  setLead(leadMinutes);
  if (leadWaitMinutes(leadMinutes) > 0) {
    refuse(TrainingRefusal::Exhausted, leadWaitMinutes(leadMinutes));
    return;
  }
  setSession(session() + 1);
  course_ = std::string{course.substr(0, MaxCourseText)};
  waitForAnswer();
  enter(TrainingPhase::Requested);
  aborted_ = false;
  askedAt_ = now;
  resendNow();
}

void TrainingClient::phase(TrainingPhase phase, double /*now*/) {
  if (phase == TrainingWord::phase()) {
    return;
  }
  enter(phase);
  if (phase == TrainingPhase::Idle) {
    course_.clear();
  }
  resendNow();
}

void TrainingClient::giveUp(TrainingRefusal refusal, std::int32_t waitMinutes) {
  refuse(refusal, waitMinutes);
  enter(TrainingPhase::Idle);
  course_.clear();
}

void TrainingClient::hear(const TrainingAnswer& answer, double /*now*/) {
  if (answer.player != word().player || answer.session != session() || gate() != Gate::Waiting) {
    return;
  }
  if (answer.refusal == TrainingRefusal::None) {
    go(answer.spot);
    enter(TrainingPhase::Granted);
  } else {
    giveUp(answer.refusal, answer.waitMinutes);
  }
}

void TrainingClient::hear(const TrainingTable& table) {
  if (table.revision < table_.revision) {
    return;
  }
  table_ = table;
  const TrainingSeat& seat = table_.seats.at(word().player);
  if (seat.session == session() && seat.phase == TrainingPhase::Idle &&
      seat.ended != TrainingEnd::Released && activePhase(phase())) {
    aborted_ = true;
  }
}

bool TrainingClient::takeAbort() {
  return std::exchange(aborted_, false);
}

bool TrainingWord::acknowledged(const TrainingSeat& seat) const {
  if (seat.leadMinutes != word_.leadMinutes || seat.asleep != word_.asleep) {
    return false;
  }
  const bool idle = word_.phase == TrainingPhase::Idle || word_.phase == TrainingPhase::Aborted;
  if (seat.session != word_.session) {
    return idle && seat.session < word_.session;
  }
  if (idle) {
    return seat.phase == TrainingPhase::Idle;
  }
  return seat.phase == word_.phase || seat.phase == TrainingPhase::Idle;
}

std::vector<Message> TrainingClient::outbox(double now) {
  std::vector<Message> out;
  if (!due(now, bounds_.resend)) {
    return out;
  }
  if (gate() == Gate::Waiting) {
    out.emplace_back(TrainingAsk{
        .player = word().player, .session = session(), .course = course_, .leadMinutes = lead()});
  } else if (phase() != TrainingPhase::Requested && !acknowledged(table_.seats.at(word().player))) {
    out.emplace_back(word());
  }
  if (!out.empty()) {
    sent(now);
  }
  return out;
}

void TrainingClient::tick(double now) {
  if (gate() == Gate::Waiting && now - askedAt_ > bounds_.requested) {
    giveUp(TrainingRefusal::Busy, waitMinutes());
    resendNow();
  }
}

void TrainingClient::reset() {
  const std::uint32_t kept = session();
  *this = TrainingClient{word().player, bounds_};
  setSession(kept);
}

} // namespace dwe::game::coop
