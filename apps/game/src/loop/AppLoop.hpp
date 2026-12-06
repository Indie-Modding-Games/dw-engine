#pragma once

#include <memory>
#include <optional>

#include "frame_stats.hpp"
#include "loop/FramePhases.hpp"
#include "loop/FrameState.hpp"

namespace dwe::app {

class ControlLink;
struct AppCore;
struct AppGame;
struct AutotestHost;
struct FrameInput;
struct FrameOutput;
struct TickStages;

// The run's loop: each frame takes the events in, runs the ticks its time pays for through the
// scheduler, updates the game and the UI and draws them.
class AppLoop {
public:
  AppLoop(AppCore& core, AppGame& game);
  ~AppLoop();
  AppLoop(const AppLoop&) = delete;
  AppLoop& operator=(const AppLoop&) = delete;
  AppLoop(AppLoop&&) = delete;
  AppLoop& operator=(AppLoop&&) = delete;

  // Runs the frames until the game ends; the process's exit code when the GPU stops responding.
  [[nodiscard]] std::optional<int> run();
  [[nodiscard]] AutotestHost& host();

private:
  // False when an autotest's route is over and nothing keeps the game up.
  [[nodiscard]] bool frame();
  void runTicks();
  void present();

  AppCore& core_;
  AppGame& game_;
  FrameState state_;
  FramePhases phases_;
  FrameStats frameStats_;
  std::unique_ptr<ControlLink> control_;
  std::unique_ptr<TickStages> ticks_;
  std::unique_ptr<FrameInput> input_;
  std::unique_ptr<FrameOutput> output_;
};

} // namespace dwe::app
