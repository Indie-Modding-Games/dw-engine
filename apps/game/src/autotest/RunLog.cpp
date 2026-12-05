#include "autotest/RunLog.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cstdlib>
#include <format>
#include <string_view>
#include <utility>

#include "common.hpp"
#include "field/scene/MapShown.hpp"

namespace dwe::app {
namespace {

// The exit code of a run that passed with walk_to or wait steps skipped by --skip-steps.
constexpr int PartialExitCode = 2;

// The failure of the whole run, the validation layer's messages and the log's [error] lines
// included; empty when it passed.
std::string runFailure(const std::optional<std::string>& result,
                       std::optional<std::uint64_t> validationMessages, std::uint64_t errors) {
  std::string failure = result.value_or("the run stopped before its end");
  if (validationMessages) {
    const std::uint64_t messages = *validationMessages;
    core::logInfo("autotest: validation layer on, {} messages", messages);
    if (messages > 0 && failure.empty()) {
      failure = std::format("the validation layer reported {} messages", messages);
    }
  } else {
    // Without the layer there is nothing to count, so the run passes or fails on its route and its
    // log alone.
    core::logInfo("autotest: validation layer {}, messages not checked", validationState(false));
  }
  core::logInfo("autotest: {} [error] lines in the log", errors);
  if (errors > 0 && failure.empty()) {
    failure = std::format("the log has {} [error] lines", errors);
  }
  return failure;
}

} // namespace

RunLog::RunLog() {
  // Script errors, assets that fail to load and the like only reach the log: any of them fails the
  // run.
  core::addLogSink([errors = errors_](core::LogLevel level, std::string_view) {
    if (level == core::LogLevel::Error) {
      errors->fetch_add(1, std::memory_order_relaxed);
    }
  });
}

void RunLog::fail(std::string message) {
  if (!result_) {
    result_ = std::move(message);
  }
}

void RunLog::finish() {
  result_ = textFailures_.empty() ? std::string{}
                                  : std::format("{} text check(s) failed, the first: {}",
                                                textFailures_.size(), textFailures_.front());
}

void RunLog::stepDone(std::string line) {
  core::logInfo("autotest: {}", line);
  stepLog_.push_back(std::move(line));
}

void RunLog::skip(std::string note) {
  core::logWarning("autotest: {}", note);
  skipped_.push_back(std::move(note));
}

void RunLog::summarize(const AutotestRoute& route, const FrameStats& stats) const {
  core::logInfo("autotest: route {} ({}), {} of {} steps", route.name,
                autotestDeviceName(route.device), stepLog_.size(), route.steps.size());
  for (const MapChangeTiming& change : mapChanges_) {
    core::logInfo("autotest: map change {} -> {}: loaded in {:.2f} ms, ready in {:.2f} ms",
                  change.from, change.to, change.loadMilliseconds, change.totalMilliseconds);
  }
  for (const std::string& note : skipped_) {
    core::logWarning("autotest: {}", note);
  }
  core::logInfo("autotest: frame times, all: {}", FrameStats::describe(stats.overall()));
  core::logInfo("autotest: frame times, steady: {}", FrameStats::describe(stats.steady()));
}

int RunLog::verdict(std::span<const std::string> skipKinds,
                    std::optional<std::uint64_t> validationMessages) const {
  const std::string failure =
      runFailure(result_, validationMessages, errors_->load(std::memory_order_relaxed));
  if (!failure.empty()) {
    core::logError("autotest: FAIL: {}", failure);
    return EXIT_FAILURE;
  }
  // Skipping the steps that move the player or check the field leaves the run unproven: it is only
  // partial.
  std::string kinds;
  for (const std::string_view kind : {std::string_view{"walk_to"}, std::string_view{"wait"}}) {
    if (std::ranges::find(skipKinds, kind) != skipKinds.end()) {
      kinds += kinds.empty() ? std::string{kind} : std::format(", {}", kind);
    }
  }
  if (!kinds.empty()) {
    core::logWarning("autotest: PASS (partial: skipped {})", kinds);
    return PartialExitCode;
  }
  core::logInfo("autotest: PASS");
  return EXIT_SUCCESS;
}

} // namespace dwe::app
