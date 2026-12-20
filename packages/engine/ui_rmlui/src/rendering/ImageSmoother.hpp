#pragma once

#include <UpscaleCache.hpp>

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

// An image a source asks to smooth, doubled by the texture upscaler the field's models get
// (render::upscaleRgba: alpha interpolated like a colour, transparent texels taking their opaque
// neighbours' colour first) until it is SmoothUpscaleWidth wide. Straight alpha in and out.
[[nodiscard]] std::vector<std::byte> smoothImage(std::uint32_t width, std::uint32_t height,
                                                 std::vector<std::byte> pixels,
                                                 std::uint32_t doublings,
                                                 const render::UpscaleCache* cache);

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
  // Where the smoothed images keep their upscaled pixels, so each is upscaled once; none upscales
  // them on every load.
  void setCache(std::shared_ptr<const render::UpscaleCache> cache) { cache_ = std::move(cache); }
  [[nodiscard]] const render::UpscaleCache* cache() const { return cache_.get(); }
  // Smooths a texture's straight-alpha pixels.
  void start(Rml::TextureHandle texture, std::uint32_t width, std::uint32_t height,
             std::vector<std::byte> pixels, std::uint32_t doublings);
  // Hands each finished smoothing to `use` and forgets it.
  void finish(const std::function<void(Rml::TextureHandle, const Smoothing&)>& use);
  // Stops the texture's smoothing; it is joined once finished, so none blocks a frame.
  void abandon(Rml::TextureHandle texture);

private:
  struct Work {
    std::shared_ptr<Smoothing> job;
    std::jthread thread;
  };

  std::shared_ptr<const render::UpscaleCache> cache_;
  std::map<Rml::TextureHandle, Work> works_;
  std::vector<Work> abandoned_;
  std::shared_ptr<std::mutex> turn_ = std::make_shared<std::mutex>();
};

} // namespace dwe::ui
