#include "ScreenshotTaker.hpp"

#include <CoreLog.hpp>
#include <Platform.hpp>
#include <Renderer.hpp>

#include <format>
#include <system_error>
#include <utility>

#include "common.hpp"
#include "screenshot.hpp"

namespace dwe::app {

namespace {

constexpr int MaxSameSecondShots = 100;

} // namespace

std::optional<std::filesystem::path> screenshotsFolder() {
  auto data = platform::userDataFolder(UserDataOrganization, UserDataApplication);
  if (!data) {
    core::logWarning("screenshot: no folder for the screenshots: {}", data.error().message);
    return std::nullopt;
  }
  return *data / ScreenshotsFolderName;
}

std::filesystem::path screenshotPath(const std::filesystem::path& folder, const std::tm& local) {
  const std::string stem =
      std::format("dwe-{:04}{:02}{:02}-{:02}{:02}{:02}", local.tm_year + 1900, local.tm_mon + 1,
                  local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
  std::filesystem::path path = folder / (stem + ".png");
  std::error_code error;
  for (int number = 2; number <= MaxSameSecondShots && std::filesystem::exists(path, error);
       ++number) {
    path = folder / std::format("{}-{}.png", stem, number);
  }
  return path;
}

ScreenshotTaker::ScreenshotTaker(std::optional<std::filesystem::path> folder)
    : folder_{std::move(folder)} {}

void ScreenshotTaker::take(render::Renderer& renderer, const std::tm& local) {
  if (!folder_ || shot_) {
    return;
  }
  std::error_code error;
  std::filesystem::create_directories(*folder_, error);
  const std::filesystem::path path = screenshotPath(*folder_, local);
  shot_ = std::make_shared<Shot>(Shot{.file = path.filename().string()});
  renderer.captureNextFrame([shot = shot_, path](core::Result<rhi::CapturedImage> captured) {
    auto written = writeCapturedFrame(std::move(captured), path);
    if (written) {
      core::logInfo("screenshot: saved {}", path.string());
    } else {
      core::logWarning("screenshot: not saved: {}", written.error().message);
    }
    shot->written = written.has_value();
    shot->done = true;
  });
}

void ScreenshotTaker::update(ui::Ui& ui, double frameSeconds) {
  if (shot_ && shot_->done) {
    ui.setSetting(ScreenshotFileSetting, shot_->written ? shot_->file : std::string{});
    shot_.reset();
    cardSeconds_ = ScreenshotCardSeconds;
    ui.show(ScreenshotNoticeDocument);
    return;
  }
  if (cardSeconds_ > 0.0) {
    cardSeconds_ -= frameSeconds;
    if (cardSeconds_ <= 0.0) {
      ui.hide(ScreenshotNoticeDocument);
    }
  }
}

} // namespace dwe::app
