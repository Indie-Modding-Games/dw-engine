#include "run/AppCore.hpp"

#include <CoreLog.hpp>
#include <LogRing.hpp>

#include "bug_report.hpp"
#include "flow/MovieFlow.hpp"
#include "game_audio.hpp"
#include "launcher_choices/launcher_choices.hpp"
#include "platform/TouchControls.hpp"

namespace dwe::app {

AppCore::AppCore(const Options& requested)
    : logTail{core::keepLogTail(ReportLogLines)}, options{requested} {}

AppCore::~AppCore() = default;

std::expected<void, int> AppCore::open() {
  auto created = platform::Platform::create();
  if (!created) {
    core::logError("{}", created.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  platform.emplace(std::move(*created));
  stuckAudioExit.emplace(exitCode);
  sound.emplace(openGameAudio(options.audioCapture));
  if (auto opened = tools.open(options); !opened) {
    core::logError("{}", opened.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  if (tools.autotest != nullptr && tools.autotest->settings()) {
    config = UserConfig::readOnly(options, *tools.autotest->settings());
  } else {
    config = UserConfig::read(options, tools.autotest == nullptr && !options.control);
  }
  launcherRun = launcherApplies(options, LauncherPlatform);
  if (auto opened = shell.open(*platform, options, config, launcherRun, drawnClips); !opened) {
    return opened;
  }
  return openScreens();
}

std::expected<void, int> AppCore::openScreens() {
  graphicsStart.emplace(shell.device(), options, config.settings, tools.autotest != nullptr,
                        config.file.has_value());
  if (auto created = figures.create(shell.renderer(), shell.uiRenderer(), shell.content().files(),
                                    graphicsStart->options(), graphicsStart->upscaleCache());
      !created) {
    return created;
  }
  touch =
      std::make_unique<TouchControls>(shell.renderer(), shell.content().files(), config.settings);
  movies = std::make_unique<MoviePlayer>(shell.renderer(), *sound, shell.content().files(), options,
                                         tools.autotest.get());
  return ui.create({.platform = *platform,
                    .stage = uiStage(shell),
                    .options = options,
                    .config = config,
                    .sound = *sound,
                    .autotest = tools.autotest.get()});
}

} // namespace dwe::app
