#include <CoreLog.hpp>
#include <StoryRunner.hpp>

#include <string>
#include <utility>

#include "messages.hpp"
#include "runner/ScriptFlow.hpp"

namespace dwe::game::story {

core::Result<StoryRunner> StoryRunner::create(SectionHost& host, std::uint32_t ticksPerFrame,
                                              StoryFlowPorts ports, StoryFlowRules rules) {
  if (ticksPerFrame == 0) {
    return core::fail(std::string{messages::NoTicksPerFrame});
  }
  return StoryRunner{host, ticksPerFrame, std::move(ports), rules};
}

StoryRunner::StoryRunner(SectionHost& host, std::uint32_t ticksPerFrame, StoryFlowPorts ports,
                         StoryFlowRules rules)
    : parts_{.clock = runner::FrameClock{ticksPerFrame},
             .stack = runner::SectionStack{host},
             .wait = {},
             .continuations = {},
             .map = {},
             .hold = runner::PlayerHold{ports.control},
             .variables = runner::FlowVariables{ports.state, rules},
             .audience = runner::ScriptAudience{std::move(ports.frameSystems)},
             .mapChange = ports.mapChange,
             .pending = std::nullopt,
             .changingMap = false} {}

RequestOutcome StoryRunner::request(SectionRef section, StartTiming timing, SectionSource source) {
  if (source == SectionSource::Cell && !busy() && parts_.map.missing(section)) {
    return RequestOutcome::Accepted;
  }
  if (busy()) {
    std::uint16_t running = parts_.map.script().value_or(section.script);
    if (parts_.pending) {
      running = parts_.pending->ref.script;
    } else if (!parts_.stack.empty()) {
      running = parts_.stack.running().front().script;
    }
    core::logDebug("{}", messages::formatMessage(messages::RequestDropped, section.section,
                                                 section.script, running));
    return RequestOutcome::Dropped;
  }
  if (timing == StartTiming::Now) {
    runner::ScriptFlow{parts_}.beginScript(section, source);
  } else {
    parts_.pending = runner::PendingSection{.ref = section, .source = source};
  }
  return RequestOutcome::Accepted;
}

RequestOutcome StoryRunner::requestMapSection(std::uint16_t section, StartTiming timing,
                                              SectionSource source) {
  const std::optional<std::uint16_t> script = parts_.map.script();
  if (!script) {
    core::logDebug("[port:story] callScriptSection (script_interp.c:2244): section {} of the map's "
                   "script, but no set_script ran on this map; dropped",
                   section);
    return RequestOutcome::Dropped;
  }
  return request({.script = *script, .section = section}, timing, source);
}

void StoryRunner::tick() {
  if (parts_.clock.tick()) {
    runner::ScriptFlow{parts_}.runFrame();
  }
}

void StoryRunner::enterMap(std::int32_t map) {
  runner::ScriptFlow{parts_}.enterMap(map);
}

void StoryRunner::dropMapChangeArrival() {
  if (parts_.changingMap) {
    parts_.continuations.dropArrival();
  }
}

void StoryRunner::arriveWith(std::uint16_t section) {
  if (parts_.changingMap) {
    core::logDebug("{}", messages::formatMessage(messages::ArrivalKept, section));
    return;
  }
  // script_interp.c: scriptInstruction46to58 leaves the arrival on the stack; the field played the
  // change, so map.c: scriptTickChangeMap's part (enterMap) runs it once the map is in.
  core::logDebug("{}", messages::formatMessage(messages::PortArriveWith, section));
  parts_.continuations.push(runner::RunSection{.section = section});
  parts_.changingMap = true;
}

core::Result<void> StoryRunner::setScript(std::int64_t script, std::int64_t map) {
  if (auto set = parts_.map.set(script, map); !set) {
    return set;
  }
  parts_.continuations.push(runner::MapLoaded{});
  return {};
}

core::Result<void> StoryRunner::sectionOnExit(std::int64_t section) {
  if (section != NoArrivalSection && !runner::isSectionNumber(section)) {
    return core::fail(messages::formatMessage(messages::NoSuchSection, section));
  }
  core::logDebug("{}", messages::formatMessage(messages::PortSectionOnExit, section));
  runner::RunSection next;
  if (section != NoArrivalSection) {
    next.section = static_cast<std::uint16_t>(section);
  }
  parts_.continuations.push(next);
  parts_.variables.restore();
  return {};
}

void StoryRunner::freezeWorld() {
  runner::ScriptFlow{parts_}.freezeWorld();
}

void StoryRunner::endScript() {
  runner::ScriptFlow{parts_}.endScript();
}

} // namespace dwe::game::story
