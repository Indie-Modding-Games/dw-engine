#include "screenshot.hpp"

#include <AssetsImage.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <fstream>
#include <ios>
#include <utility>
#include <vector>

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

float commonestShare(const rhi::CapturedImage& captured) {
  constexpr std::size_t PixelBytes = 4;
  std::vector<std::uint32_t> colours(captured.pixels.size() / PixelBytes);
  if (colours.empty()) {
    return 0.0F;
  }
  std::memcpy(colours.data(), captured.pixels.data(), colours.size() * PixelBytes);
  std::ranges::sort(colours);
  std::ptrdiff_t most = 0;
  for (auto run = colours.begin(); run != colours.end();) {
    const auto next = std::ranges::upper_bound(run, colours.end(), *run);
    most = std::max(most, next - run);
    run = next;
  }
  return static_cast<float>(most) / static_cast<float>(colours.size());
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
