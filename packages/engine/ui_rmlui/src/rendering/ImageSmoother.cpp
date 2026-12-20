#include "rendering/ImageSmoother.hpp"

#include <chrono>
#include <span>
#include <stop_token>
#include <utility>

namespace dwe::ui {
// In place, through plain pointers: whole sprite sheets go through it, and a checked access per
// byte made that slow in debug builds.
void premultiplyAlpha(std::vector<std::byte>& pixels) {
  constexpr std::size_t Channels = 4;
  constexpr unsigned MaxValue = 255;
  std::byte* pixel = pixels.data();
  std::byte* const end = pixel + (pixels.size() / Channels * Channels);
  for (; pixel != end; pixel += Channels) {
    const auto alpha = std::to_integer<unsigned>(pixel[3]);
    if (alpha == MaxValue) {
      continue;
    }
    for (std::size_t channel = 0; channel < 3; ++channel) {
      const auto value = std::to_integer<unsigned>(pixel[channel]);
      pixel[channel] = static_cast<std::byte>(((value * alpha) + (MaxValue / 2)) / MaxValue);
    }
  }
}

void ImageSmoother::start(Rml::TextureHandle texture, std::uint32_t width, std::uint32_t height,
                          std::vector<std::byte> pixels, std::uint32_t doublings,
                          ImageSmoothing smooth) {
  auto job = std::make_shared<Smoothing>();
  job->width = width << doublings;
  job->height = height << doublings;
  std::jthread thread{[job, turn = turn_, smooth = std::move(smooth), width, height,
                       pixels = std::move(pixels), doublings](const std::stop_token& stop) mutable {
    const std::scoped_lock lock{*turn};
    if (!stop.stop_requested()) {
      const auto start = std::chrono::steady_clock::now();
      job->pixels = smooth(width, height, std::move(pixels), doublings);
      premultiplyAlpha(job->pixels);
      job->milliseconds =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
              .count();
    }
    job->finished.store(true, std::memory_order_release);
  }};
  works_.insert_or_assign(texture, Work{.job = std::move(job), .thread = std::move(thread)});
}

void ImageSmoother::finish(const std::function<void(Rml::TextureHandle, const Smoothing&)>& use) {
  std::erase_if(abandoned_, [](const Work& work) {
    return work.job->finished.load(std::memory_order_acquire);
  });
  for (auto work = works_.begin(); work != works_.end();) {
    const Smoothing& job = *work->second.job;
    if (!job.finished.load(std::memory_order_acquire)) {
      ++work;
      continue;
    }
    use(work->first, job);
    work = works_.erase(work);
  }
}

void ImageSmoother::abandon(Rml::TextureHandle texture) {
  if (const auto work = works_.find(texture); work != works_.end()) {
    work->second.thread.request_stop();
    abandoned_.push_back(std::move(work->second));
    works_.erase(work);
  }
}

} // namespace dwe::ui
