#pragma once

#include <CoreLog.hpp>
#include <InputState.hpp>
#include <Platform.hpp>

#include <memory>

#include "ScreenshotTaker.hpp"
#include "bug_reporter.hpp"
#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "minimap_setting.hpp"
#include "stream/StreamDirector.hpp"

namespace dwe::app {

class ConsoleCommands;
class CoopLink;
class GameStarts;
class MovieFlow;
class PlatformShell;
class SettingsApply;
class UiShell;
struct TouchControls;
struct UserConfig;

// The frame's interface pass after the game's update: the console's changes, the movie's end,
// the bug report, the add-ons and the UI's own update.
class UiFrame {
public:
  struct Deps {
    platform::Platform& platform;
    PlatformShell& shell;
    const Options& options;
    UiShell& ui;
    PlayFlow& flow;
    ConsoleCommands& console;
    SettingsApply& settings;
    MovieFlow& movies;
    GameStarts& starts;
    TouchControls& touch;
    std::shared_ptr<core::LogRing> logTail;
    const UserConfig& config;
    script::ScriptVm& scripts;
    const assets::VirtualFileSystem& files;
    const CoopLink& coop;
    const input::InputState& input;
  };

  UiFrame(const Deps& deps, FrameState& state);

  void update();

private:
  void updateWorldMap();
  void report();
  void screenshot();

  Deps deps_;
  FrameState& state_;
  BugReporter bugReporter_;
  ScreenshotTaker screenshots_;
  stream::StreamDirector streamEffects_;
  MinimapCover minimapCover_;
};

} // namespace dwe::app
