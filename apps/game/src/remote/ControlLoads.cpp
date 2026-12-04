#include "remote/ControlLoads.hpp"

#include <dwe/core/log.hpp>

#include <charconv>
#include <format>

#include "flow/title/TitleScreen.hpp"
#include "loop/FrameClock.hpp"
#include "platform/PlatformShell.hpp"
#include "run/RunTools.hpp"
#include "screenshot.hpp"

namespace dwe::app {

core::Result<void> ControlLoads::load(const ControlRequest& request) {
  if (request.path) {
    return loadSave(*request.path);
  }
  return loadMap(request.text);
}

core::Result<void> ControlLoads::runScript(std::string_view code) {
  return deps_.scripts.runString(code, "control");
}

core::Result<void> ControlLoads::loadSave(const std::filesystem::path& path) {
  auto staged = stageRouteSave(path);
  if (!staged) {
    return std::unexpected{staged.error()};
  }
  deps_.tools.controlSaves.replace(*staged);
  Options& options = deps_.options;
  options.saves = *staged;
  options.startMap.reset();
  options.newGame = false;
  const game::save::SlotId slot{.kind = game::save::SlotKind::Manual, .index = 1};
  options.load = slot;
  core::logInfo("control: loading {}", path.string());
  return playFrom({.load = slot, .backup = false, .saveTo = std::nullopt, .choice = std::nullopt});
}

core::Result<void> ControlLoads::loadMap(const std::string& text) {
  // A map, or a map and the exit to enter by: "twna01" or "twna01,2".
  const std::size_t comma = text.find(',');
  int exit = 0;
  if (comma != std::string::npos) {
    const std::string_view digits = std::string_view{text}.substr(comma + 1);
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), exit);
    if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) {
      return core::fail(std::format("load: '{}': expected <map>[,<exit>]", text));
    }
  }
  deps_.options.startMap = text.substr(0, comma);
  deps_.options.startExit = exit;
  deps_.options.load.reset();
  core::logInfo("control: a new game on {}", text);
  return playFrom(
      {.load = std::nullopt, .backup = false, .saveTo = std::nullopt, .choice = std::nullopt});
}

core::Result<void> ControlLoads::playFrom(const PlayStart& start) {
  deps_.commands.drop(deps_.tools.autotest.get());
  deps_.title.hide();
  if (auto started = deps_.flow.play(start); !started) {
    return core::fail(std::format("load: {}", started.error().message));
  }
  deps_.clock.restart();
  return {};
}

void ControlLoads::screenshot(const std::filesystem::path& path, ControlShotDone done) {
  std::error_code ignored;
  if (path.has_parent_path()) {
    std::filesystem::create_directories(path.parent_path(), ignored);
  }
  deps_.shell.renderer().captureNextFrame(
      [path, done = std::move(done)](core::Result<rhi::CapturedImage> captured) {
        if (!captured) {
          done(std::unexpected{captured.error()});
          return;
        }
        if (auto written = writeScreenshot(std::move(*captured), path); !written) {
          done(std::unexpected{written.error()});
          return;
        }
        done(path.string());
      });
}

core::Result<void> ControlLoads::trace(const std::optional<std::filesystem::path>& path) {
  if (!path) {
    deps_.tools.trace.reset();
    return {};
  }
  auto opened = StateTrace::open(*path);
  if (!opened) {
    return std::unexpected{opened.error()};
  }
  deps_.tools.trace = std::move(*opened);
  return {};
}

} // namespace dwe::app
