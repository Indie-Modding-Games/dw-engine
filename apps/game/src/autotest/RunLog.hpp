#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "autotest/AutotestRoute.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/MapShown.hpp"
#include "frame_stats.hpp"

namespace dwe::app {

// What a run found: its result, the steps done and skipped, the checks that failed, the map
// changes it saw and the [error] lines the log had; the summary and the verdict come from it.
class RunLog {
public:
  // Counts the [error] lines logged from now on.
  RunLog();

  // Stops the run with a failure; the first one stands.
  void fail(std::string message);
  [[nodiscard]] bool finished() const { return result_.has_value(); }
  // The route is over: it passes unless a text check failed on the way.
  void finish();
  void stepDone(std::string line);
  // A step the run could not check, logged and kept for the summary.
  void skip(std::string note);
  // A text check that failed; the route goes on and fails at its end.
  void textCheckFailed(std::string failure) { textFailures_.push_back(std::move(failure)); }
  void mapChanged(const MapChangeTiming& timing) { mapChanges_.push_back(timing); }
  // The number of the next screenshot, from 1.
  [[nodiscard]] int nextScreenshot() { return ++screenshots_; }

  void summarize(const AutotestRoute& route, const FrameStats& stats) const;
  [[nodiscard]] int verdict(std::span<const std::string> skipKinds,
                            std::optional<std::uint64_t> validationMessages) const;

private:
  std::optional<std::string> result_; // empty on success, else the failure
  std::vector<std::string> stepLog_;
  // Steps the screen could not run (a window larger than the desktop), for the report.
  std::vector<std::string> skipped_;
  // The text checks that failed, for the route's result at its end.
  std::vector<std::string> textFailures_;
  std::vector<MapChangeTiming> mapChanges_;
  int screenshots_ = 0;
  // The [error] lines logged since the route was loaded; shared with the log sink, which outlives
  // the driver.
  std::shared_ptr<std::atomic<std::uint64_t>> errors_ =
      std::make_shared<std::atomic<std::uint64_t>>(0);
};

} // namespace dwe::app
