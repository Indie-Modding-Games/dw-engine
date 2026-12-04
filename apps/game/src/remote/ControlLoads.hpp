#pragma once

#include <dwe/core/error.hpp>
#include <dwe/script/script_vm.hpp>

#include <filesystem>
#include <optional>

#include "dev/control/RemoteControl.hpp"
#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "options.hpp"
#include "dev/control/RemoteControl.hpp"

namespace dwe::app {

class FrameClock;
class PlatformShell;
class TitleScreen;
struct RunTools;
struct SessionCommands;

// The control channel's loads (a save or a map), its screenshots, its trace and its quit.
class ControlLoads {
public:
  struct Deps {
    PlatformShell& shell;
    Options& options;
    PlayFlow& flow;
    TitleScreen& title;
    SessionCommands& commands;
    FrameClock& clock;
    script::ScriptVm& scripts;
    RunTools& tools;
    FrameState& state;
  };

  explicit ControlLoads(const Deps& deps) : deps_{deps} {}

  [[nodiscard]] core::Result<void> load(const ControlRequest& request);
  void screenshot(const std::filesystem::path& path, ControlShotDone done);
  [[nodiscard]] core::Result<void> trace(const std::optional<std::filesystem::path>& path);
  [[nodiscard]] core::Result<void> runScript(std::string_view code);
  void quit() { deps_.state.running = false; }

private:
  [[nodiscard]] core::Result<void> loadSave(const std::filesystem::path& path);
  [[nodiscard]] core::Result<void> loadMap(const std::string& text);
  // A game from a save or on a map, built as the title's start builds one.
  [[nodiscard]] core::Result<void> playFrom(const PlayStart& start);

  Deps deps_;
};

} // namespace dwe::app
