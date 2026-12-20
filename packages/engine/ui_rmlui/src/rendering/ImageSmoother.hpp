#pragma once

#include <UiHostGfx.hpp>

#include <RmlUi/Core/Types.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace dwe::ui {

// RmlUi draws with premultiplied alpha; images from files have straight alpha. An opaque pixel
// stays as it is.
void premultiplyAlpha(std::vector<std::byte>& pixels);

// An image smoothed on a thread of its own.
struct Smoothing {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  // Premultiplied, once finished; empty when it was abandoned before it started.
  std::vector<std::byte> pixels;
  double milliseconds = 0.0;
  std::atomic<bool> finished{false};
};

// Smooths images on threads of their own, so the frame that first draws one does not wait: the
// title's pictures take seconds to smooth the first time. One smooths at a time: the upscaler
// already spreads each image over the processor's threads.
class ImageSmoother {
public:
  // Smooths a texture's straight-alpha pixels.
  void start(Rml::TextureHandle texture, std::uint32_t width, std::uint32_t height,
             std::vector<std::byte> pixels, std::uint32_t doublings, ImageSmoothing smooth);
  // Hands each finished smoothing to `use` and forgets it.
  void finish(const std::function<void(Rml::TextureHandle, const Smoothing&)>& use);
  // Stops the texture's smoothing; it is joined once finished, so none blocks a frame.
  void abandon(Rml::TextureHandle texture);

private:
  struct Work {
    std::shared_ptr<Smoothing> job;
    std::jthread thread;
  };

  std::map<Rml::TextureHandle, Work> works_;
  std::vector<Work> abandoned_;
  std::shared_ptr<std::mutex> turn_ = std::make_shared<std::mutex>();
};

} // namespace dwe::ui
