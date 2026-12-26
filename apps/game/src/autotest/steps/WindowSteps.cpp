#include <CoreLog.hpp>
#include <RenderFrameCompare.hpp>

#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "autotest/steps/Steps.hpp"
#include "screenshot.hpp"

namespace dwe::app {
namespace {

using WindowStepKind = AutotestStep::Kind;

// Frames after a resize, a screenshot or a mode change that the steady frame times leave out.
constexpr int SettleFrames = 10;
// Frames the window size must keep before a resize counts as done.
constexpr int StableFrames = 5;
// Some window managers apply a change late: a resize waits this long before judging the size.
constexpr double MinimumSeconds = 0.5;
// A screenshot with more of one colour than this says so in the log.
constexpr float PlainShare = 0.8F;

// Asks the renderer for the next frame, written as a PNG in the shots folder.
void captureShot(const StepContext& context, const std::filesystem::path& folder) {
  CaptureProgress& capture = context.progress.capture;
  capture.shot = std::make_shared<int>(0);
  capture.shotMessage = std::make_shared<std::string>();
  const std::string stem = std::format("{}-{:02}-{}", context.route.name,
                                       context.log.nextScreenshot(), context.step.text);
  context.host.renderer->captureNextFrame([state = capture.shot, message = capture.shotMessage,
                                           folder,
                                           stem](core::Result<rhi::CapturedImage> captured) {
    if (!captured) {
      *state = 2;
      *message = captured.error().message;
      return;
    }
    const std::filesystem::path path =
        folder / std::format("{}-{}x{}.png", stem, captured->width, captured->height);
    if (const float share = commonestShare(*captured); share > PlainShare) {
      core::logWarning("autotest: {:.0f} % of screenshot {} is one colour: was its map drawn?",
                       share * 100.0F, stem);
    }
    if (auto written = writeScreenshot(std::move(*captured), path); !written) {
      *state = 2;
      *message = written.error().message;
      return;
    }
    *state = 1;
    *message = path.string();
  });
  context.host.stats->skipNext(SettleFrames);
}

render::FrameView viewOf(const rhi::CapturedImage& image) {
  return render::FrameView{.width = image.width, .height = image.height, .pixels = image.pixels};
}

// expect_frame: whether the captured frame passes for the remembered one, failing past the timeout.
bool compareFrame(const StepContext& context, const rhi::CapturedImage& captured) {
  const AutotestStep& step = context.step;
  const auto reference = context.remembered.frames.find(step.text);
  if (reference == context.remembered.frames.end()) {
    context.fail(std::format("the frame {} was not remembered", step.text));
    return false;
  }
  const render::FrameDifference difference =
      render::compareFrames(viewOf(reference->second), viewOf(captured));
  if (render::framesAlike(difference, step.frameLimits)) {
    core::logInfo("autotest: the frame passes for {} (layout {:.3f}, detail {:.2f})", step.text,
                  difference.layout, difference.detail);
    return true;
  }
  core::logInfo("autotest: the frame does not pass yet for {} (layout {:.3f}, detail {:.2f})",
                step.text, difference.layout, difference.detail);
  if (context.now - context.progress.start >= step.timeout) {
    context.fail(std::format("the frame does not pass for {}: layout {:.3f} (at most {:.3f}), "
                             "detail {:.2f} (at most {:.2f})",
                             step.text, difference.layout, step.frameLimits.layout,
                             difference.detail, step.frameLimits.detail));
  }
  return false;
}

// Asks the window for the step's mode or size.
void requestWindow(const StepContext& context) {
  const AutotestStep& step = context.step;
  platform::Window& window = *context.host.window;
  core::Result<void> changed;
  if (step.kind == WindowStepKind::Fullscreen) {
    changed = window.setFullscreen(step.flag);
  } else {
    if (window.isFullscreen()) {
      changed = window.setFullscreen(false);
    }
    if (changed) {
      changed = window.setSize(step.size.width, step.size.height);
    }
  }
  if (!changed) {
    context.fail(changed.error().message);
  }
}

bool fullscreenSettled(const StepContext& context, rhi::Extent extent) {
  const AutotestStep& step = context.step;
  if (context.host.window->isFullscreen() != step.flag) {
    if (context.progress.extentMoved ||
        context.now - context.progress.start <= step.timeout / 2.0) {
      return false;
    }
    // An X display with no window manager (Xvfb) ignores the request: the window neither changes
    // mode nor size. The step is skipped there, as --skip-steps fullscreen would.
    context.log.skip(
        std::format("fullscreen {} skipped: the window manager did not apply it (window {}x{})",
                    step.flag ? "on" : "off", extent.width, extent.height));
    return true;
  }
  core::logInfo("autotest: fullscreen {} at {}x{}", step.flag ? "on" : "off", extent.width,
                extent.height);
  return true;
}

bool sizeSettled(const StepContext& context, rhi::Extent extent) {
  const platform::PixelSize wanted = context.step.size;
  // setSize takes window units, which are not pixels on high-density displays.
  const platform::PixelSize windowSize = context.host.window->windowSize();
  if (windowSize.width == wanted.width && windowSize.height == wanted.height) {
    return true;
  }
  if (context.now - context.progress.start <= context.step.timeout / 2.0) {
    return false;
  }
  // A window larger than the desktop's usable area is up to the window manager, which may refuse
  // it: the step is skipped there, and the route runs it on a larger screen
  // (apps/docs/guides/vertical-slice.md).
  const auto usable = context.host.window->usableDisplaySize();
  if (usable && (wanted.width > usable->width || wanted.height > usable->height)) {
    context.log.skip(std::format(
        "resize to {}x{} skipped: the desktop's usable area is {}x{}; the window is {}x{}",
        wanted.width, wanted.height, usable->width, usable->height, windowSize.width,
        windowSize.height));
    return true;
  }
  context.fail(std::format("the window is {}x{} ({}x{} pixels), not {}x{}", windowSize.width,
                           windowSize.height, extent.width, extent.height, wanted.width,
                           wanted.height));
  return false;
}

} // namespace

bool runScreenshot(const StepContext& context) {
  CaptureProgress& capture = context.progress.capture;
  if (context.route.textFit && !capture.shot && context.host.ui != nullptr) {
    reportTextOverflows(context, context.host.ui->overflowingTexts());
  }
  if (!context.shots) {
    core::logInfo("autotest: screenshot {} skipped (no --shots folder)", context.step.text);
    return true;
  }
  if (!capture.shot) {
    captureShot(context, *context.shots);
    return false;
  }
  if (*capture.shot == 0) {
    return false;
  }
  if (*capture.shot == 2) {
    context.fail(*capture.shotMessage);
    return false;
  }
  core::logInfo("autotest: screenshot {}", *capture.shotMessage);
  return true;
}

bool runFrame(const StepContext& context) {
  CaptureProgress& capture = context.progress.capture;
  if (!capture.frame) {
    capture.frame = std::make_shared<std::optional<core::Result<rhi::CapturedImage>>>();
    context.host.renderer->captureNextFrame(
        [frame = capture.frame](core::Result<rhi::CapturedImage> captured) {
          *frame = std::move(captured);
        });
    return false;
  }
  if (!capture.frame->has_value()) {
    return false;
  }
  core::Result<rhi::CapturedImage> captured = std::move(**capture.frame);
  capture.frame = nullptr;
  if (!captured) {
    context.fail(captured.error().message);
    return false;
  }
  if (context.step.kind == WindowStepKind::RememberFrame) {
    context.remembered.frames.insert_or_assign(context.step.text, std::move(*captured));
    return true;
  }
  return compareFrame(context, *captured);
}

bool runResize(const StepContext& context) {
  StepProgress& progress = context.progress;
  context.host.stats->skipNext(SettleFrames);
  const rhi::Extent extent = context.host.renderer->targetExtent();
  if (!progress.begun) {
    progress.begun = true;
    requestWindow(context);
    progress.lastExtent = extent;
    return false;
  }
  if (extent.width != progress.lastExtent.width || extent.height != progress.lastExtent.height) {
    progress.lastExtent = extent;
    progress.stableFrames = 0;
    progress.extentMoved = true;
    return false;
  }
  ++progress.stableFrames;
  if (progress.stableFrames < StableFrames || context.now - progress.start < MinimumSeconds) {
    return false;
  }
  return context.step.kind == WindowStepKind::Fullscreen ? fullscreenSettled(context, extent)
                                                         : sizeSettled(context, extent);
}

} // namespace dwe::app
