#pragma once

#include <dwe/core/error.hpp>
#include <dwe/core/math.hpp>
#include <dwe/rhi/device.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "autotest/AutotestHost.hpp"
#include "autotest/AutotestRoute.hpp"
#include "autotest/Conditions.hpp"
#include "autotest/Controls.hpp"
#include "autotest/HoldSchedule.hpp"
#include "autotest/RunLog.hpp"

namespace dwe::app {

// A walk_to's state.
struct WalkProgress {
  std::vector<glm::vec3> path;
  glm::vec3 lastPosition{0.0F};
  double lastProgress = 0.0;
  double lastClick = -1.0;
  glm::vec2 unstick{0.0F};
  double unstickUntil = -1.0;
  int clickBackoff = 0;
  bool clickTook = false;
  double lastNoticeConfirm = -1.0;
  // The time walked before an encounter on the way, while it lasts (negative: none).
  double walked = -1.0;
  // With `encounters: win`: the running encounter's fight was told to end won.
  bool encounterWon = false;
};

// A frame asked of the renderer: a screenshot's (0 waiting, 1 written, 2 failed) or the one
// remember_frame and expect_frame take.
struct CaptureProgress {
  std::shared_ptr<int> shot;
  std::shared_ptr<std::string> shotMessage;
  std::shared_ptr<std::optional<core::Result<rhi::CapturedImage>>> frame;
};

// The state of the step being run.
struct StepProgress {
  double start = 0.0;
  std::uint64_t startTick = 0;
  std::uint32_t mapSerial = 0;
  // when: its conditions did not hold, so its block is skipped.
  bool skipBlock = false;
  bool begun = false;
  int phase = 0;
  int attempts = 0;
  double lastAnswer = -1.0;
  WalkProgress walk;
  // win_after: when the fight on screen showed (negative: none), and whether it was ended.
  double battleSince = -1.0;
  bool battleWon = false;
  // menu: the last tap; menu_select on a page with tabs: the tabs stepped to look for the entry.
  double lastTry = -1.0;
  int tabSteps = 0;
  // resize and fullscreen
  rhi::Extent lastExtent{};
  int stableFrames = 0;
  bool extentMoved = false;
  CaptureProgress capture;
};

// What remember and remember_frame keep for later steps, by name.
struct Remembered {
  std::map<std::string, std::string, std::less<>> settings;
  std::map<std::string, rhi::CapturedImage, std::less<>> frames;
};

// Plugs in the route's virtual gamepad; true once the input sees it. A gamepad the platform cannot
// plug in fails the run.
[[nodiscard]] bool ensureAutotestGamepad(const AutotestHost& host, Controls& controls, RunLog& log);

// What a step runs with: this frame's host and time, its own progress and the run's shared parts.
struct StepContext {
  const AutotestHost& host;
  const AutotestRoute& route;
  const AutotestStep& step;
  std::size_t index;
  double now;
  // The logic ticks run so far.
  std::uint64_t ticks;
  StepProgress& progress;
  Controls& controls;
  HoldSchedule& holds;
  RunLog& log;
  Remembered& remembered;
  // Where screenshots go; nothing skips them.
  const std::optional<std::filesystem::path>& shots;
  // The ground point of a click step the keys' walk control takes as a walk order.
  std::optional<glm::vec3>& walkOrder;

  [[nodiscard]] AutotestDevice device() const { return step.device.value_or(route.device); }
  // The device a confirm or a cancel goes through: the gamepad on a gamepad step, the keys
  // otherwise.
  [[nodiscard]] AutotestDevice pressDevice() const;
  [[nodiscard]] std::string setting(std::string_view name) const {
    return autotestSetting(host, name);
  }
  // Fails the run at this step.
  void fail(std::string_view problem) const;
  // Plugs in the route's virtual gamepad; true once the input sees it.
  [[nodiscard]] bool ensureGamepad() const;
};

} // namespace dwe::app
