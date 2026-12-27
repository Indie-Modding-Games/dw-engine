#include "platform/GraphicsStart.hpp"

#include <ContentUserData.hpp>
#include <CoreLog.hpp>
#include <Platform.hpp>
#include <SystemCheck.hpp>

#include <algorithm>
#include <cstdlib>
#include <string_view>
#include <thread>

#include "common.hpp"
#include "platform/DeviceMemory.hpp"
#include "platform/GraphicsNotice.hpp"

namespace dwe::app {

GraphicsStart::GraphicsStart(rhi::Device& device, const Options& options, UserSettings& settings,
                             bool autotest, bool keepsCaches)
    : gpu_(rhi::deviceGpu(device)), start_(startGraphicsOptions(settings)), quality_{gpu_.name} {
  softwareMode_ =
      softwareModeActive(parseSoftwareMode(options.softwareMode).value_or(SoftwareMode::Auto),
                         gpu_.kind == rhi::GpuKind::Software, autotest);
  if (softwareMode_) {
    autoReason_ = "software";
    startSoftware(settings);
  }
  // Weak cards (integrated, Compatible12) start unchosen options balanced, auto quality on.
  compatiblePath_ = rhi::vulkanPath(device) == rhi::VulkanPath::Compatible12;
  weakGpu_ = !softwareMode_ && !autotest && !options.lowPerformance &&
             (gpu_.kind == rhi::GpuKind::Integrated || compatiblePath_);
  if (weakGpu_) {
    startWeak(settings);
  }
  const DeviceMemory memory = DeviceMemory::current(options.phoneMemory);
  settings.maps.shortOfMemory = isShort(memory);
  if (settings.maps.shortOfMemory) {
    core::logInfo("game: {} MiB of memory: the maps' pictures are halved and none is read ahead",
                  memory.mebibytes);
  }
  // The launcher's low-performance mode starts the run from the potato preset; --graphics still
  // overrides on top of it, and the player can change each option in the menus as usual.
  if (options.lowPerformance) {
    startLowPerformance();
  }
  if (options.graphics) {
    start_ = withGraphicsFlag(start_, *options.graphics).value_or(start_);
  }
  compatibleNotice_ = !softwareMode_ && !autotest && compatiblePath_;
  noticeSeconds_ = softwareMode_ || compatibleNotice_ ? SoftwareNoticeSeconds : 0.0;
  // HD scenery's and the models' upscales, kept under the user's data like the settings (not by
  // autotests).
  std::optional<std::filesystem::path> upscaleFolder;
  if (keepsCaches) {
    if (const auto data =
            platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication)) {
      upscaleFolder = *data / "cache" / "upscale";
    }
  }
  upscaleCache_ = std::make_shared<const render::UpscaleCache>(upscaleFolder);
}

void GraphicsStart::startSoftware(UserSettings& settings) {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read once at start; nothing sets it.
  const char* lpThreads = std::getenv("LP_NUM_THREADS");
  const unsigned threads = softwareThreads(
      lpThreads != nullptr ? std::optional<std::string_view>{lpThreads} : std::nullopt,
      std::thread::hardware_concurrency());
  const int level = startQuality(threads);
  automaticKnobs_ = unchosenKnobs(settings);
  start_ = withQuality(start_, level, automaticKnobs_);
  start_.autoQuality = settings.graphics.autoQuality.value_or(true);
  if (automaticKnobs_.test(knobIndex(GraphicsKnob::Weather))) {
    settings.graphics.weatherDefault = qualityStep(level).weather;
  }
  settings.maps.flowDefault = qualityStep(level).flow;
  quality_.startSoftware(level, start_.frameLimit > 0 ? start_.frameLimit : SoftwareFrameLimit);
  core::logInfo("game: software mode on {} ({} threads): quality {}, scale {}%, {} fps limit, "
                "automatic quality {}",
                gpu_.name, threads, level, start_.renderScale, start_.frameLimit,
                start_.autoQuality ? "on" : "off");
}

void GraphicsStart::startWeak(const UserSettings& settings) {
  automaticKnobs_ = unchosenKnobs(settings);
  automaticKnobs_.reset(knobIndex(GraphicsKnob::FrameLimit));
  automaticKnobs_.reset(knobIndex(GraphicsKnob::Weather));
  start_ = withPreset(start_, GraphicsPreset::Balanced, automaticKnobs_);
  start_.autoQuality = settings.graphics.autoQuality.value_or(true);
  quality_.startWeak();
  autoReason_ = compatiblePath_ ? "compatible" : "integrated";
  core::logInfo("game: weak graphics card {} ({}): the options not chosen start balanced, "
                "automatic quality {}",
                gpu_.name, autoReason_, start_.autoQuality ? "on" : "off");
}

void GraphicsStart::startLowPerformance() {
  const GraphicsOptions kept = start_;
  start_ = potatoGraphicsOptions();
  start_.renderScale = kept.renderScale;
  start_.frameLimit = kept.frameLimit;
  start_.autoQuality = kept.autoQuality;
  automaticKnobs_ &= GraphicsKnobs{}
                         .set(knobIndex(GraphicsKnob::RenderScale))
                         .set(knobIndex(GraphicsKnob::FrameLimit));
}

void GraphicsStart::publish(ui::Ui& ui, GraphicsChanger& graphics) const {
  graphics.setAutomatic(automaticKnobs_);
  if (weakGpu_) {
    graphics.setAutomaticPreset(GraphicsPreset::Balanced);
  }
  ui.setSetting(GraphicsModeSetting, std::string{gpu_.kind == rhi::GpuKind::Software ? "processor"
                                                 : compatiblePath_                   ? "compatible"
                                                                                     : "card"});
  ui.setSetting(GraphicsGpuSetting, gpu_.name);
  ui.setSetting(GraphicsAutoReasonSetting, autoReason_);
  ui.setSetting(SoftwareModeSetting, softwareMode_);
  if (softwareMode_ || compatibleNotice_) {
    showGraphicsNotice(ui, compatibleNotice_, noticeReason(compatibleNotice_));
  }
}

bool GraphicsStart::tickNotice(double frameSeconds, bool showingMovie, ui::UiScreens& ui) {
  if (noticeSeconds_ <= 0.0 || showingMovie) {
    return noticeSeconds_ > 0.0;
  }
  noticeSeconds_ -= std::clamp(frameSeconds, 0.0, MaxFrameSeconds);
  if (noticeSeconds_ <= 0.0) {
    ui.hide(SoftwareNoticeDocument);
  }
  return noticeSeconds_ > 0.0;
}

} // namespace dwe::app
