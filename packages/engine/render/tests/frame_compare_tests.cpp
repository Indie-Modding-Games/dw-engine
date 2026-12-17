#include <RenderFrameCompare.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

using dwe::render::compareFrames;
using dwe::render::FrameDifference;
using dwe::render::FrameLimits;
using dwe::render::framesAlike;
using dwe::render::FrameView;

namespace {

constexpr std::uint32_t FrameWidth = 320;
constexpr std::uint32_t FrameHeight = 180;

struct Frame {
  std::uint32_t width = FrameWidth;
  std::uint32_t height = FrameHeight;
  std::vector<std::byte> pixels;

  [[nodiscard]] FrameView view() const {
    return {.width = width, .height = height, .pixels = pixels};
  }
};

void put(Frame& frame, std::uint32_t x, std::uint32_t y, int red, int green, int blue) {
  const std::size_t at = ((std::size_t{y} * frame.width) + x) * 4;
  frame.pixels[at] = static_cast<std::byte>(std::clamp(red, 0, 255));
  frame.pixels[at + 1] = static_cast<std::byte>(std::clamp(green, 0, 255));
  frame.pixels[at + 2] = static_cast<std::byte>(std::clamp(blue, 0, 255));
  frame.pixels[at + 3] = std::byte{255};
}

// A room-like frame: a dark wall over a lit floor, with a shelf of thin stripes.
Frame roomFrame(std::uint32_t width = FrameWidth, std::uint32_t height = FrameHeight,
                int light = 0) {
  Frame frame{.width = width,
              .height = height,
              .pixels = std::vector<std::byte>(std::size_t{width} * height * 4)};
  for (std::uint32_t y = 0; y < height; ++y) {
    for (std::uint32_t x = 0; x < width; ++x) {
      const bool floor = y * 2 > height;
      const bool shelf = !floor && (x * 16 / width) % 2 == 0;
      const int base = floor ? 150 : (shelf ? 70 : 40);
      put(frame, x, y, base + light + 20, base + light, base + light - 20);
    }
  }
  return frame;
}

Frame noisy(Frame frame) {
  std::mt19937 random{462};
  std::uniform_int_distribution<int> swing{-120, 120};
  for (std::uint32_t y = 0; y < frame.height; ++y) {
    for (std::uint32_t x = 0; x < frame.width; ++x) {
      const std::size_t at = ((std::size_t{y} * frame.width) + x) * 4;
      put(frame, x, y, std::to_integer<int>(frame.pixels[at]) + swing(random),
          std::to_integer<int>(frame.pixels[at + 1]) + swing(random),
          std::to_integer<int>(frame.pixels[at + 2]) + swing(random));
    }
  }
  return frame;
}

} // namespace

TEST_CASE("the same frame is alike itself") {
  const Frame frame = roomFrame();
  const FrameDifference difference = compareFrames(frame.view(), frame.view());
  CHECK(difference.layout == doctest::Approx(0.0));
  CHECK(difference.detail == doctest::Approx(1.0));
  CHECK(framesAlike(difference, FrameLimits{}));
}

TEST_CASE("a lighter look is alike") {
  const Frame reference = roomFrame();
  const Frame frame = roomFrame(FrameWidth, FrameHeight, 12);
  const FrameDifference difference = compareFrames(reference.view(), frame.view());
  CHECK(difference.layout < 0.06);
  CHECK(framesAlike(difference, FrameLimits{}));
}

TEST_CASE("coloured noise over the scene is not alike") {
  const Frame reference = roomFrame();
  const FrameDifference difference = compareFrames(reference.view(), noisy(roomFrame()).view());
  CHECK(difference.detail > 3.0);
  CHECK_FALSE(framesAlike(difference, FrameLimits{}));
}

TEST_CASE("a black frame is not alike the room") {
  const Frame reference = roomFrame();
  Frame black = roomFrame();
  std::ranges::fill(black.pixels, std::byte{0});
  CHECK_FALSE(framesAlike(compareFrames(reference.view(), black.view()), FrameLimits{}));
}

TEST_CASE("frames too small or short of pixels are not alike") {
  const Frame reference = roomFrame();
  Frame cut = roomFrame();
  cut.pixels.resize(cut.pixels.size() / 2);
  CHECK_FALSE(framesAlike(compareFrames(reference.view(), cut.view()), FrameLimits{}));
  const Frame tiny = roomFrame(8, 8);
  CHECK_FALSE(framesAlike(compareFrames(reference.view(), tiny.view()), FrameLimits{}));
}
