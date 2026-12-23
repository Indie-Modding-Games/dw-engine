#pragma once

#include <Platform.hpp>

#include "core/settings/StyleNotice.hpp"
#include "flow/PlayFlow.hpp"
#include "frame_rate_cap.hpp"
#include "loop/FrameState.hpp"
#include "software_mode.hpp"

namespace dwe::app {

class GameStarts;
class GraphicsChanger;
class GraphicsStart;
class PlatformShell;
class RemoteControl;
class TitleFlow;
struct UserConfig;

// After the frame is drawn: the pipeline cache kept, the graphics notice and the automatic
// quality, a save's load behind its indicator, and the wait to the next frame.
class FramePacer {
public:
  struct Deps {
    platform::Platform& platform;
    PlatformShell& shell;
    ui::Ui& ui;
    UserConfig& config;
    GraphicsStart& graphicsStart;
    GraphicsChanger& graphics;
    PlayFlow& flow;
    TitleFlow& title;
    GameStarts& starts;
    RemoteControl* control;
  };

  FramePacer(const Deps& deps, const FrameState& state);

  void afterDraw(bool drawn, bool showingMovie);

private:
  void keepPipelines();
  void tune(bool drawn, bool showingMovie);
  void wait(bool drawn);

  Deps deps_;
  const FrameState& state_;
  FrameRateCap frameRateCap_;
  StyleNotice styleNotice_;
  FrameLimiter frameLimiter_;
  double limiterWaited_ = 0.0;
  // Seconds of play before the pipeline cache is kept (the first scenes' pipelines are built).
  double pipelineCacheSaveLeft_ = 15.0;
};

} // namespace dwe::app
