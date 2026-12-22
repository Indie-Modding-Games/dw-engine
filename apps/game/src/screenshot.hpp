#pragma once

#include <CoreError.hpp>
#include <FrameCapture.hpp>

#include <ctime>
#include <filesystem>

namespace dwe::app {

// Writes a frame the renderer captured (Renderer::captureNextFrame) as a PNG file: the screenshots
// of autotests and bug reports.
core::Result<void> writeScreenshot(rhi::CapturedImage captured, const std::filesystem::path& path);
// The same for the renderer's answer as it comes: its failure is the result.
core::Result<void> writeCapturedFrame(core::Result<rhi::CapturedImage> captured,
                                      const std::filesystem::path& path);

// The local time now: the names of screenshots and bug reports, and the title's hour.
[[nodiscard]] std::tm localNow();

} // namespace dwe::app
