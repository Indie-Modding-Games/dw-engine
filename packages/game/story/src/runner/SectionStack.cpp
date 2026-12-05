#include "runner/SectionStack.hpp"

#include <CoreAssert.hpp>
#include <CoreLog.hpp>

#include <numeric>
#include <ranges>

#include "messages.hpp"

namespace dwe::game::story::runner {

void SectionStack::push(SectionRef section, SectionHandle handle) {
  sections_.push_back({.ref = section, .handle = handle});
}

bool SectionStack::open(SectionRef section) {
  auto handle = host_->start(section);
  if (!handle) {
    core::logError("{}", messages::formatMessage(messages::SectionMissing, section.script,
                                                 section.section, handle.error().message));
    return false;
  }
  push(section, *handle);
  return true;
}

SectionStep SectionStack::resume(ResumeValue value) {
  DWE_ASSERT(!sections_.empty());
  return host_->resume(sections_.back().handle, value);
}

SectionRef SectionStack::top() const {
  DWE_ASSERT(!sections_.empty());
  return sections_.back().ref;
}

core::Result<void> SectionStack::jump(const FileJump& jump) {
  if (jump.linkDepth == 0) {
    // A tail jump: nothing is left to return to, so the target takes the jumping section's place.
    host_->close(sections_.back().handle);
    sections_.pop_back();
  } else {
    const SectionRef from = sections_.back().ref;
    const std::uint64_t depth = heldLinkDepth() + jump.linkDepth;
    if (depth > MaxLinkDepth) {
      return core::fail(messages::formatMessage(messages::TooDeep, from.script, from.section, depth,
                                                MaxLinkDepth));
    }
    sections_.back().linkDepth = jump.linkDepth;
  }
  auto handle = host_->start(jump.target);
  if (!handle) {
    return core::fail(messages::formatMessage(messages::SectionMissing, jump.target.script,
                                              jump.target.section, handle.error().message));
  }
  push(jump.target, *handle);
  return {};
}

core::Result<void> SectionStack::returnFromTop() {
  // script_interp.c: popScriptStack: the section a jump left waits under the top one and takes
  // over again. The stack has no 8-frame limit here (MaxLinkDepth).
  const RunningSection top = sections_.back();
  host_->close(top.handle);
  sections_.pop_back();
  if (sections_.empty()) {
    // A jump_return with an empty stack reads outside the original's script stack (script_interp.c:
    // scriptInstruction10to27), so it is an error rather than a rule
    // (apps/docs/architecture/story-interpreter.md, Q11).
    return core::fail(
        messages::formatMessage(messages::ReturnWithNothing, top.ref.script, top.ref.section));
  }
  // The section that jumped gets nil back from its jump_to_file and the subroutine it jumped from
  // returns; it is counted again when it next jumps.
  sections_.back().linkDepth = 0;
  return {};
}

void SectionStack::closeAll() {
  for (const RunningSection& section : sections_ | std::views::reverse) {
    host_->close(section.handle);
  }
  sections_.clear();
}

std::vector<SectionRef> SectionStack::running() const {
  return sections_ | std::views::transform(&RunningSection::ref) | std::ranges::to<std::vector>();
}

std::vector<RunningSectionLines> SectionStack::lines() const {
  return sections_ | std::views::transform([this](const RunningSection& running) {
           return RunningSectionLines{.ref = running.ref, .lines = host_->lines(running.handle)};
         }) |
         std::ranges::to<std::vector>();
}

std::uint64_t SectionStack::heldLinkDepth() const {
  return std::accumulate(
      sections_.begin(), sections_.end(), std::uint64_t{0},
      [](std::uint64_t depth, const RunningSection& section) { return depth + section.linkDepth; });
}

} // namespace dwe::game::story::runner
