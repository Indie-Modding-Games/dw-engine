#pragma once

#include <memory>

#include "loop/BlackBox.hpp"
#include "loop/CommandDispatch.hpp"
#include "loop/EventPump.hpp"
#include "loop/FramePacer.hpp"
#include "loop/FramePresenter.hpp"
#include "loop/FrameTiming.hpp"
#include "loop/FrameUpdate.hpp"
#include "loop/PhoneSignals.hpp"
#include "loop/UiFrame.hpp"

namespace dwe::app {

struct AppCore;
struct AppGame;

// What the loop shares with each frame's stages besides the run and its game.
struct FrameLoop {
  FrameState& state;
  FramePhases& phases;
  FrameStats& frameStats;
  RemoteControl* control;
};

// Before the ticks: the events in, the frame's time, and after them the UI's commands.
struct FrameInput {
  FrameInput(AppCore& core, AppGame& game, const FrameLoop& loop);

  PhoneSignals phone;
  EventPump pump;
  FrameTiming timing;
  CommandDispatch dispatch;
};

// After the ticks: the game's update, the UI's, the frame drawn and the wait to the next.
struct FrameOutput {
  FrameOutput(AppCore& core, AppGame& game, const FrameLoop& loop);

  FrameUpdate update;
  UiFrame ui;
  FramePresenter presenter;
  FramePacer pacer;
  // Null when nobody asked for it.
  std::unique_ptr<BlackBox> blackBox = BlackBox::asked();
};

} // namespace dwe::app
