#pragma once

#include <Audio.hpp>
#include <Platform.hpp>

#include "flow/PlayFlow.hpp"
#include "frame_stats.hpp"
#include "loop/FramePhases.hpp"
#include "loop/FrameState.hpp"
#include "slow_frame_log.hpp"

namespace dwe::app {

class Autotest;
class CoopLink;
class FrameClock;
class RemoteControl;
class SettingsApply;

// The frame's time: the seconds since the last frame, the ticks they pay for (the game speed's and
// a quick battle's, the control channel's and the autotest's steering) and the game time they move.
class FrameTiming {
public:
  struct Deps {
    platform::Platform& platform;
    audio::Audio& sound;
    PlayFlow& flow;
    const CoopLink& coop;
    SettingsApply& settings;
    FrameClock& clock;
    FramePhases& phases;
    FrameStats& frameStats;
    Autotest* autotest;
    RemoteControl* control;
  };

  FrameTiming(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {}

  void start();

private:
  void measure(double now);
  void steer(int ticks, double gameSeconds);

  Deps deps_;
  FrameState& state_;
  SlowFrameLog slowFrames_;
};

} // namespace dwe::app
