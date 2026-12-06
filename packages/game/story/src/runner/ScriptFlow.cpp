#include "runner/ScriptFlow.hpp"

#include <CoreLog.hpp>

#include <string>
#include <utility>

#include "messages.hpp"
#include "runner/SectionFlow.hpp"

namespace dwe::game::story::runner {

void ScriptFlow::runFrame() {
  if (const std::optional<PendingSection> pending = std::exchange(parts_->pending, std::nullopt)) {
    beginScript(pending->ref, pending->source);
    return;
  }
  // script_interp.c: tickScript ticks the boxes and the scripted moves before anything else, also
  // during a map change.
  if (parts_->busy()) {
    parts_->audience.scriptFrame();
  }
  if (parts_->changingMap) {
    return;
  }
  // A continuation runs at the start of the frame after the section that left it.
  if (const std::optional<RunSection> next = parts_->continuations.takeNext()) {
    continueWith(*next);
    return;
  }
  if (parts_->stack.empty()) {
    return;
  }
  parts_->audience.frameBegan();
  if (const std::optional<ResumeValue> value = parts_->wait.frame()) {
    SectionFlow{*parts_}.run(*value);
  }
}

void ScriptFlow::beginScript(SectionRef section, SectionSource source) {
  // script_interp.c: callScriptSection.
  parts_->hold.begin(section, source);
  parts_->audience.scriptBegins();
  parts_->variables.begin();
  core::logDebug("{}", messages::formatMessage(messages::PortBeginScript, section.script,
                                               section.section, source == SectionSource::Event,
                                               parts_->variables.atStart()));
  parts_->audience.scriptStarted();
  startSection(section);
}

void ScriptFlow::startSection(SectionRef section) {
  // script_interp.c: getScriptSection gives a null pointer for a section the script lacks, and the
  // interpreter reads the bytes at address 0, which end the script at once (measured: an NPC talk
  // whose section is missing does nothing). A talk or a step on such a section is no error.
  const SectionSource source = parts_->hold.source();
  if (source != SectionSource::Event && source != SectionSource::Cell) {
    if (parts_->stack.open(section)) {
      SectionFlow{*parts_}.run(std::nullopt);
    }
    return;
  }
  auto handle = parts_->stack.start(section);
  if (!handle) {
    core::logDebug("{}", messages::formatMessage(messages::PortTalkWithoutSection, section.script,
                                                 section.section));
    if (source == SectionSource::Cell) {
      parts_->map.noteMissing(section);
    }
    return;
  }
  parts_->stack.push(section, *handle);
  SectionFlow{*parts_}.run(std::nullopt);
}

void ScriptFlow::enterMap(std::int32_t map) {
  parts_->map.entered(map);
  const bool scripted = std::exchange(parts_->changingMap, false);
  core::logDebug("{}", messages::formatMessage(messages::PortEnterMap, map, scripted));
  if (!isSectionNumber(map)) {
    core::logError("{}", messages::formatMessage(messages::NoMapHeadSection, map));
    if (scripted) {
      finishScript();
    }
    return;
  }
  // map.c: changeMap starts the map-head section over whatever runs; the continuations stay.
  closeSections();
  parts_->pending.reset();
  parts_->continuations.dropNext();
  beginScript({.script = MapHeadScript, .section = static_cast<std::uint16_t>(map)},
              SectionSource::Event);
  if (!scripted) {
    return;
  }
  // map.c: scriptTickChangeMap holds the player again once the map is in, and tickScript goes on
  // in the same frame with the arrival section the chain left. Freezing only while a script runs
  // is an engine guard against holding the player with no script to let go.
  parts_->hold.unfreeze();
  core::logDebug("{}", messages::formatMessage(messages::PortMapChangeDone, parts_->busy(),
                                               parts_->continuations.continuing()));
  if (!parts_->busy()) {
    // map.c: scriptTickChangeMap gives the player back when the chain ended the script.
    parts_->hold.release();
    return;
  }
  freezeWorld();
  if (const std::optional<RunSection> next = parts_->continuations.takeNext()) {
    continueWith(*next);
  }
}

void ScriptFlow::endScript() {
  if (parts_->changingMap || !parts_->busy()) {
    return;
  }
  closeSections();
  parts_->continuations.clear();
  parts_->pending.reset();
  parts_->continuations.dropNext();
  finishScript();
}

void ScriptFlow::freezeWorld() {
  const StoryFlowRules& rules = parts_->variables.rules();
  core::logDebug("{}", messages::formatMessage(messages::PortFreeze, !parts_->hold.frozen(),
                                               rules.talkFacingTrigger));
  if (parts_->hold.freeze()) {
    parts_->variables.freeze();
    // script_interp.c: scriptPauseGame turns the two sides of a talk to each other unless the talk
    // trigger says not to; the trigger is cleared afterwards.
    if (parts_->hold.source() == SectionSource::Event && parts_->variables.talkFacing()) {
      parts_->audience.talkFrozen(parts_->hold.sectionAtStart());
    }
  }
  parts_->variables.clearTalkFacing();
}

void ScriptFlow::changeMap(const MapChangeWait& change) {
  // script_interp.c: scriptInstruction46to58 freezes, picks the name and leaves the arrival on the
  // stack; tickScript then drops the section, puts the frozen variable back and starts the change.
  freezeWorld();
  const bool showName =
      parts_->variables.chooseShowName(parts_->hold.source() == SectionSource::Event);
  core::logDebug("{}",
                 messages::formatMessage(messages::PortMapChangeWait, change.map, change.exit,
                                         change.arrival.value_or(NoArrivalSection), showName));
  parts_->continuations.push(RunSection{.section = change.arrival});
  closeSections();
  parts_->audience.scriptStopped();
  parts_->variables.restore();
  parts_->changingMap = true;
  if (parts_->mapChange != nullptr) {
    parts_->mapChange->startMapChange(change.map, change.exit, showName);
  }
}

std::optional<ResumeValue> ScriptFlow::returnFromScript() {
  // script_interp.c: returnFromScriptFile.
  closeSections();
  while (const std::optional<Continuation> next = parts_->continuations.pop()) {
    if (const auto* section = std::get_if<RunSection>(&*next)) {
      core::logDebug("{}", messages::formatMessage(messages::PortPopRunSection,
                                                   section->section.value_or(NoArrivalSection)));
      parts_->continuations.continueAt(*section);
      return std::nullopt;
    }
    const bool opened = openMapEntrySection();
    core::logDebug("{}", messages::formatMessage(messages::PortPopMapLoaded,
                                                 parts_->map.script().value_or(0), opened));
    if (opened) {
      return ResumeValue{};
    }
  }
  finishScript();
  return std::nullopt;
}

bool ScriptFlow::openMapEntrySection() {
  const std::optional<std::uint16_t> script = parts_->map.script();
  if (!script) {
    core::logError("{}", std::string{messages::NoMapScript});
    return false;
  }
  const SectionRef entry{.script = *script, .section = MapEntrySection};
  auto handle = parts_->stack.start(entry);
  if (!handle) {
    // Most maps have no entry section (script_interp.c: getScriptSection gives none).
    core::logDebug("{}", messages::formatMessage(messages::NoEntrySection, entry.script,
                                                 handle.error().message));
    return false;
  }
  parts_->stack.push(entry, *handle);
  return true;
}

void ScriptFlow::continueWith(const RunSection& next) {
  if (!next.section) {
    // script_interp.c: setMapHeadActive points at the map-head script's end, which returns again.
    core::logDebug("{}", std::string{messages::PortMapHeadEnd});
  } else if (const std::optional<std::uint16_t> script = parts_->map.script(); !script) {
    core::logError("{}", std::string{messages::NoMapScript});
  } else if (parts_->stack.open({.script = *script, .section = *next.section})) {
    SectionFlow{*parts_}.run(std::nullopt);
    return;
  }
  if (const std::optional<ResumeValue> value = returnFromScript()) {
    SectionFlow{*parts_}.run(*value);
  }
}

void ScriptFlow::finishScript() {
  // script_interp.c: tickScript, once the script is over.
  core::logDebug("{}", messages::formatMessage(messages::PortFinish,
                                               parts_->variables.rules().frozenVariable,
                                               parts_->variables.atStart(), parts_->hold.frozen()));
  parts_->audience.scriptStopped();
  parts_->variables.restore();
  parts_->hold.finish();
}

void ScriptFlow::closeSections() {
  parts_->stack.closeAll();
  parts_->wait.clear();
}

} // namespace dwe::game::story::runner
