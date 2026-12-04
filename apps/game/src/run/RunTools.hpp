#pragma once

#include <dwe/core/error.hpp>

#include <filesystem>
#include <memory>
#include <optional>

#include "autotest/Autotest.hpp"
#include "control_log.hpp"
#include "control_socket.hpp"
#include "options.hpp"
#include "state_trace.hpp"

namespace dwe::app {

// A saves folder made for one run (a route's or the control channel's load_save), removed when it
// goes or is replaced.
class StagedSaves {
public:
  StagedSaves() = default;
  StagedSaves(const StagedSaves&) = delete;
  StagedSaves& operator=(const StagedSaves&) = delete;
  StagedSaves(StagedSaves&&) = delete;
  StagedSaves& operator=(StagedSaves&&) = delete;
  ~StagedSaves() { clear(); }

  void replace(std::filesystem::path folder);
  void clear();
  [[nodiscard]] const std::optional<std::filesystem::path>& folder() const { return folder_; }

private:
  std::optional<std::filesystem::path> folder_;
};

// A route's load_save: the save copied as slot_01 into a folder of its own, which the run uses as
// its saves folder, so the run loads it as any slot and never writes next to the original.
core::Result<std::filesystem::path> stageRouteSave(const std::filesystem::path& save);

// What drives or watches a run besides the player: the autotest's route, the state trace and the
// debug control channel (remote_control.hpp). None of them exists without its option.
struct RunTools {
  // The saves folder a route's load_save made, removed when the run ends.
  StagedSaves routeSaves;
  // After the platform, so its virtual gamepad is unplugged before the platform goes.
  std::unique_ptr<Autotest> autotest;
  std::optional<StateTrace> trace;
  std::unique_ptr<ControlSocket> controlSocket;
  // The warnings and errors its log_tail gives, kept from here on.
  std::shared_ptr<ControlLog> controlLog;
  // The saves folder the control channel's last load made, removed when the game ends.
  StagedSaves controlSaves;

  // Opens the tools the options ask for; the options take the route's choices (its new game chain
  // and its save).
  core::Result<void> open(Options& options);

private:
  core::Result<void> openAutotest(Options& options);
};

} // namespace dwe::app
