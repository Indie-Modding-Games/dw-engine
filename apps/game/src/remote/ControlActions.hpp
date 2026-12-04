#pragma once

#include <dwe/core/error.hpp>
#include <dwe/input/input_state.hpp>

#include <optional>
#include <string>

#include "dev/control/RemoteControl.hpp"
#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "dev/control/RemoteControl.hpp"

namespace dwe::app {

class MapOverlay;
class MoviePlayer;
class NewGameFlow;
class PlatformShell;
struct RunTools;

// What the control channel reads from the game and changes in it while it plays.
class ControlActions {
public:
  struct Deps {
    PlatformShell& shell;
    const input::InputState& input;
    PlayFlow& flow;
    const NewGameFlow& newGame;
    const MoviePlayer& movies;
    MapOverlay& overlay;
    RunTools& tools;
    const FrameState& state;
  };

  explicit ControlActions(const Deps& deps) : deps_{deps} {}

  [[nodiscard]] ControlStatus status() const;
  [[nodiscard]] std::optional<std::string> state() const;
  [[nodiscard]] ControlLive live() const;
  [[nodiscard]] bool overlay(std::optional<bool> on);
  [[nodiscard]] core::Result<void> rescan();
  [[nodiscard]] core::Result<ControlReload> reloadMap(std::optional<std::int32_t> exit);
  [[nodiscard]] core::Result<std::string> storyState() const;
  [[nodiscard]] core::Result<void> storySet(const StoryWrite& write);
  [[nodiscard]] core::Result<void> storyRun(const StoryRun& run);
  [[nodiscard]] core::Result<ControlPreview> previewMap(const ControlRequest& request);
  [[nodiscard]] core::Result<ControlPreviewCleared> previewClear();
  [[nodiscard]] ControlLogTail logTail(std::optional<std::uint64_t> since) const;

private:
  // A movie, the opening's questions or the title over the game; empty when the game shows.
  [[nodiscard]] std::string modeOver() const;
  [[nodiscard]] core::Result<PlaySession*> playing() const;

  Deps deps_;
};

} // namespace dwe::app
