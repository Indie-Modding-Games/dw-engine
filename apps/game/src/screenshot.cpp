#include "screenshot.hpp"

#include <AssetsImage.hpp>

#include <chrono>
#include <format>
#include <fstream>
#include <ios>
#include <utility>

namespace dwe::app {

core::Result<void> writeScreenshot(rhi::CapturedImage captured, const std::filesystem::path& path) {
  const assets::Image image{
      .width = captured.width, .height = captured.height, .pixels = std::move(captured.pixels)};
  const auto png = assets::encodePng(image);
  if (!png) {
    return std::unexpected{png.error()};
  }
  std::ofstream file{path, std::ios::binary};
  if (!file.write(reinterpret_cast<const char*>(png->data()),
                  static_cast<std::streamsize>(png->size()))) {
    return core::fail(std::format("cannot write {}", path.string()));
  }
  return {};
}

core::Result<void> writeCapturedFrame(core::Result<rhi::CapturedImage> captured,
                                      const std::filesystem::path& path) {
  if (!captured) {
    return std::unexpected{captured.error()};
  }
  return writeScreenshot(std::move(*captured), path);
}

std::tm localNow() {
  const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  return local;
}

} // namespace dwe::app
