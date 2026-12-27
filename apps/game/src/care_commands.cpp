#include "care_commands.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreNumberText.hpp>
#include <PoopCareAdapter.hpp>
#include <SessionActivities.hpp>
#include <SessionDateJump.hpp>

#include <charconv>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/ui/Messages.hpp"

namespace dwe::app {

namespace {

constexpr char ArgumentSeparator = ' ';

} // namespace

void CareCommands::bind(script::ScriptVm& scripts) {
  const auto queue = [this](Kind kind) {
    return [this, kind](std::string_view argument) {
      queued_.push_back({.kind = kind, .argument = std::string{argument}});
    };
  };
  scripts.bindCommand(ToiletCommand, queue(Kind::Toilet));
  scripts.bindCommand(SleepCommand, queue(Kind::Sleep));
  scripts.bindCommand(TrainCommand, queue(Kind::Train));
  scripts.bindCommand(ScoldDebugCommand, queue(Kind::Scold));
  scripts.bindCommand(ClockSpeedCommand, queue(Kind::ClockSpeed));
  scripts.bindCommand(CarerPointsCommand, queue(Kind::CarerPoints));
  scripts.bindCommand(DateCommand, queue(Kind::Date));
  scripts.bindCommand(HealCommand, queue(Kind::Heal));
}

bool CareCommands::apply(session::GameSession& session, session::PoopCareAdapter* carer,
                         const std::function<bool()>& scoldScene) {
  const std::vector<Queued> commands = std::exchange(queued_, {});
  for (const Queued& command : commands) {
    if (!session.playing()) {
      core::logWarning("{}", core::formatMessage(messages::CareCommandFailed, messages::NoGame));
      continue;
    }
    if (command.kind == Kind::Scold && scoldScene && scoldScene()) {
      continue;
    }
    if (auto done = run(session, carer, command); !done) {
      core::logWarning("{}",
                       core::formatMessage(messages::CareCommandFailed, done.error().message));
    }
  }
  return !commands.empty();
}

core::Result<void> CareCommands::run(session::GameSession& session, session::PoopCareAdapter* carer,
                                     const Queued& command) {
  switch (command.kind) {
  case Kind::Toilet:
    session.care().useToilet();
    core::logInfo("{}", messages::CareToilet);
    return {};
  case Kind::Sleep:
    if (!session.activities().canSleep()) {
      return core::fail(std::string{messages::CannotSleep});
    }
    if (auto slept = session.activities().sleep(
            {.hasPillow = false, .area = session.field().areaResponse()});
        !slept) {
      return slept;
    }
    core::logInfo("{}", messages::CareSlept);
    return {};
  case Kind::Train:
    return train(session, command.argument);
  case Kind::Scold:
    session.care().scold();
    core::logInfo("{}", messages::CareScolded);
    return {};
  case Kind::ClockSpeed:
    return setClockSpeed(session, command.argument);
  case Kind::CarerPoints:
    return addCarerPoints(session, carer, command.argument);
  case Kind::Date:
    return changeDate(session, command.argument);
  case Kind::Heal:
    heal(session);
    return {};
  }
  return {};
}

core::Result<void> CareCommands::train(session::GameSession& session, std::string_view argument) {
  const std::size_t separator = argument.find(ArgumentSeparator);
  if (separator == std::string_view::npos) {
    return core::fail(core::formatMessage(messages::BadTrainArgument, argument));
  }
  const std::string place{argument.substr(0, separator)};
  const std::string course{argument.substr(separator + 1)};
  auto trained = session.activities().train({.place = place, .course = course});
  if (!trained) {
    return std::unexpected{trained.error()};
  }
  core::logInfo("{}", core::formatMessage(messages::CareTrained, place, course));
  return {};
}

core::Result<void> CareCommands::setClockSpeed(session::GameSession& session,
                                               std::string_view argument) {
  double speed = 0.0;
  const auto [rest, error] =
      core::fromChars(argument.data(), argument.data() + argument.size(), speed);
  if (error != std::errc{} || rest != argument.data() + argument.size() || speed < 0.0) {
    return core::fail(core::formatMessage(messages::BadClockSpeed, argument));
  }
  session.clock().setSpeed(speed);
  core::logInfo("{}", core::formatMessage(messages::ClockSpeedSet, speed));
  return {};
}

core::Result<void> CareCommands::changeDate(session::GameSession& session,
                                            std::string_view argument) {
  const auto jump = session::readDateJump(argument, session.clock());
  if (!jump) {
    return std::unexpected{jump.error()};
  }
  if (auto moved = session::jumpToDate(session, *jump); !moved) {
    return moved;
  }
  const ruleset::GameTime now = session.clock().time();
  core::logInfo("{}", core::formatMessage(messages::DateSet, now.year + 1, now.day + 1, now.hour,
                                          now.minute));
  return {};
}

void CareCommands::heal(session::GameSession& session) {
  game::partner::PartnerStats stats = session.partner().state().stats;
  stats.refill();
  session.partner().growth().setStats(stats);
  core::logInfo("{}", messages::PartnerHealed);
}

core::Result<void> CareCommands::addCarerPoints(session::GameSession& session,
                                                session::PoopCareAdapter* carer,
                                                std::string_view argument) {
  if (carer == nullptr || !carer->active()) {
    return core::fail(std::string{messages::CarerOff});
  }
  std::int32_t points = 0;
  const auto [rest, error] =
      core::fromChars(argument.data(), argument.data() + argument.size(), points);
  if (error != std::errc{} || rest != argument.data() + argument.size()) {
    return core::fail(core::formatMessage(messages::BadCarerPoints, argument));
  }
  carer->rewards().addPoints(session, points);
  core::logInfo("{}",
                core::formatMessage(messages::CarerPointsAdded, points, carer->record().score));
  return {};
}

} // namespace dwe::app
