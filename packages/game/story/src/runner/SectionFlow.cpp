#include "runner/SectionFlow.hpp"

#include <CoreLog.hpp>

#include <type_traits>
#include <variant>

#include "messages.hpp"
#include "runner/ScriptFlow.hpp"

namespace dwe::game::story::runner {

void SectionFlow::run(ResumeValue value) {
  SectionStack& stack = parts_->stack;
  std::optional<ResumeValue> next = value;
  std::uint32_t resumes = 0;
  while (next && !stack.empty()) {
    if (resumes == MaxResumesPerFrame) {
      fail(messages::formatMessage(messages::NeverWaits, stack.top().script, stack.top().section,
                                   resumes));
      return;
    }
    ++resumes;
    next = follow(stack.resume(*next));
  }
}

std::optional<ResumeValue> SectionFlow::follow(const SectionStep& step) {
  return std::visit(
      [&](const auto& outcome) -> std::optional<ResumeValue> {
        using Outcome = std::decay_t<decltype(outcome)>;
        if constexpr (std::is_same_v<Outcome, Wait>) {
          return follow(outcome);
        } else if constexpr (std::is_same_v<Outcome, SectionEnded>) {
          return ScriptFlow{*parts_}.returnFromScript();
        } else if constexpr (std::is_same_v<Outcome, SectionReturned>) {
          if (const auto returned = parts_->stack.returnFromTop(); !returned) {
            return fail(returned.error().message);
          }
          return ResumeValue{};
        } else {
          const SectionRef top = parts_->stack.top();
          return fail(messages::formatMessage(messages::SectionFailedLog, top.script, top.section,
                                              outcome.message));
        }
      },
      step);
}

std::optional<ResumeValue> SectionFlow::follow(const Wait& wait) {
  if (const auto* jump = std::get_if<FileJump>(&wait)) {
    if (const auto jumped = parts_->stack.jump(*jump); !jumped) {
      return fail(jumped.error().message);
    }
    return ResumeValue{};
  }
  if (const auto* change = std::get_if<MapChangeWait>(&wait)) {
    ScriptFlow{*parts_}.changeMap(*change);
    return std::nullopt;
  }
  return parts_->wait.follow(wait);
}

std::optional<ResumeValue> SectionFlow::fail(std::string_view message) {
  // The original cannot fail; a failed section ends as end_section does, so the chain goes on.
  core::logError("{}", message);
  core::logDebug(
      "{}", messages::formatMessage(messages::PortSectionFailed, parts_->continuations.size()));
  return ScriptFlow{*parts_}.returnFromScript();
}

} // namespace dwe::game::story::runner
