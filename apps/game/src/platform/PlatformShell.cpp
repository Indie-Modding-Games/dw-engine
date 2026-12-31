#include "platform/PlatformShell.hpp"

#include <ContentUserData.hpp>
#include <CoreLog.hpp>
#include <Platform.hpp>
#include <PlatformLocale.hpp>
#include <SystemCheck.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "card_duel/CardEffectTexts.hpp"
#include "common.hpp"
#include "content_mount.hpp"
#include "core/settings/UserConfig.hpp"
#include "drawn_clips/DrawnClipsStart.hpp"
#include "first_run/first_run.hpp"
#include "language.hpp"
#include "launcher_choices/launcher_choices.hpp"
#include "launcher_hand_off.hpp"
#include "options.hpp"
#include "platform/GameWindow.hpp"
#include "platform/GraphicsNotice.hpp"

namespace dwe::app {

namespace {

std::expected<platform::Window, int> openWindow(const Options& options) {
  auto window = openGameWindow(options);
  if (!window) {
    logDiagnosis(rhi::StartFailure{
        .stage = rhi::StartStage::Window, .result = 0, .message = window.error().message});
    return std::unexpected{EXIT_FAILURE};
  }
  return std::move(*window);
}

DisplayState startDisplayState(platform::Window& window, const UserConfig& config) {
  DisplayState display{.fullscreen = false, .uiScale = 1.0, .vsync = config.display.vsync};
  if (config.display.fullscreen) {
    if (auto changed = window.setFullscreen(true); changed) {
      display.fullscreen = true;
    } else {
      core::logWarning("game: {}", changed.error().message);
    }
  }
  return display;
}

// A file the game can make again, kept under the user's data; empty for a run without one.
std::filesystem::path cacheFile(const UserConfig& config, std::string_view name) {
  if (!config.file) {
    return {};
  }
  const auto data =
      platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication);
  return data ? *data / "cache" / name : std::filesystem::path{};
}

std::expected<std::unique_ptr<rhi::Device>, int>
openDevice(platform::Window& window, const Options& options, const UserConfig& config) {
  // Kept under the user's data like the settings, so the second start skips most shader builds.
  auto device =
      rhi::Device::create(window, {.validation = Validation,
                                   .vsync = config.display.vsync,
                                   .compatibleMode = options.compatibleMode,
                                   .forceVulkan13 = options.forceVulkan13,
                                   .pipelineCacheFile = cacheFile(config, "pipelines.bin")});
  if (!device) {
    core::logError("{}", device.error().message);
    logDiagnosis(device.error().start);
    return std::unexpected{GraphicsStartExitCode};
  }
  core::logInfo("game: validation layer {}, vsync {}",
                validationState((*device)->validation() != nullptr),
                config.display.vsync ? "on" : "off");
  return std::move(*device);
}

// The first start asks for the player's disc and reads it before anything mounts the content
// (first_run/).
StartStep handOff(platform::Platform& platform, platform::Window& window, rhi::Device& device,
                  Options& options, UserConfig& config, bool launcherRun) {
  if (launcherRun) {
    if (const std::optional<int> exit = takeLauncherHandOff(options, config.settings)) {
      return std::unexpected{*exit};
    }
    return {};
  }
  if (!needsFirstRun(options)) {
    return {};
  }
  auto installed = runFirstRun(platform, window, device, options.language);
  if (!installed) {
    core::logError("game: {}", installed.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  if (!*installed) {
    core::logInfo("game: the first start ended without a disc");
    return std::unexpected{EXIT_SUCCESS};
  }
  options.content = **installed;
  return {};
}

// The texts in the language the options, the settings or the system ask for.
std::expected<localization::Catalog, int> loadTexts(const assets::VirtualFileSystem& files,
                                                    const Options& options,
                                                    const UserConfig& config) {
  const std::vector<std::string> languages = localization::availableLanguages(files);
  auto language = startLanguage(languages, options.language, config.settings.ui.language,
                                platform::systemLanguage());
  if (!language) {
    core::logError("game: {}", language.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  auto texts = localization::Catalog::load(files, *language);
  if (!texts) {
    core::logError("game: {}", texts.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  return std::move(*texts);
}

} // namespace

StartStep PlatformShell::open(platform::Platform& platform, Options& options, UserConfig& config,
                              bool launcherRun, DrawnClips& drawnClips) {
  auto window = openWindow(options);
  if (!window) {
    return std::unexpected{window.error()};
  }
  window_.emplace(std::move(*window));
  display_ = startDisplayState(*window_, config);
  auto device = openDevice(*window_, options, config);
  if (!device) {
    return std::unexpected{device.error()};
  }
  device_ = std::move(*device);
  if (auto handed = handOff(platform, *window_, *device_, options, config, launcherRun); !handed) {
    return handed;
  }
  if (const auto archive = options.drawnClips.value_or(cacheFile(config, "drawn_clips.pak"));
      !archive.empty()) {
    auto opened = openDrawnClips(
        {.platform = platform, .window = *window_, .device = *device_, .options = options},
        archive);
    if (!opened) {
      return std::unexpected{opened.error()};
    }
    drawnClips = std::move(*opened);
  }
  auto debugUi = debug::DebugUi::create(*window_, *device_);
  if (!debugUi) {
    core::logError("{}", debugUi.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  debugUi_ = std::move(*debugUi);
  debugUi_->mountContent(options.content);
  auto renderer = render::Renderer::create(*device_);
  if (!renderer) {
    core::logError("{}", renderer.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  renderer_ = std::move(*renderer);
  // Safe mode (docs/modding/ui-addons.md): --safe-ui, or Shift held as the game starts, keeps
  // the game's own UI and leaves the player's addons folder out.
  options.safeUi = options.safeUi || platform::shiftHeld();
  auto content = mountGameContent(options, !options.safeUi, loadReport_);
  if (!content) {
    core::logError("game: {}", content.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  content_ = std::move(*content);
  if (options.tuning) {
    debugUi_->openTuning();
  }
  auto texts = loadTexts(content_->files(), options, config);
  if (!texts) {
    return std::unexpected{texts.error()};
  }
  writeCardEffects(*texts, content_->files());
  texts_.emplace(std::move(*texts));
  auto uiRenderer = ui::UiRenderer::create(*renderer_);
  if (!uiRenderer) {
    core::logError("{}", uiRenderer.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  uiRenderer_ = std::move(*uiRenderer);
  return {};
}

void PlatformShell::close() {
  uiRenderer_.reset();
  renderer_.reset();
  debugUi_.reset();
  device_.reset();
}

UiStage uiStage(PlatformShell& shell) {
  return {.size = shell.window().pixelSize(),
          .renderer = &shell.uiRenderer(),
          .files = shell.content().files(),
          .texts = shell.texts(),
          .display = shell.display(),
          .leftOutUiAddons = shell.content().leftOutUiAddonArchives(),
          .loadReport = shell.loadReport()};
}

} // namespace dwe::app
