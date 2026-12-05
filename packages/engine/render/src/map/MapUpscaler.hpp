#pragma once

#include <IndexedImage.hpp>
#include <RenderSceneryUpscale.hpp>
#include <UpscaleCache.hpp>

#include <chrono>
#include <memory>
#include <optional>
#include <span>
#include <thread>
#include <vector>

namespace dwe::render {

// Doubles a map's background in every palette variant on a thread of its own, through the upscale
// cache: an upscale under way and the cancelled ones still finishing. Each thread is joined once
// its job says it finished, so none blocks the game.
class MapUpscaler {
public:
  // Starts upscaling `background` in `palettes` (cancelling one under way).
  void start(const assets::IndexedImage& background,
             std::span<const std::vector<assets::PaletteColor>> palettes,
             std::shared_ptr<const UpscaleCache> cache);
  // The upscale under way finishes on its own and its result is dropped.
  void cancel();
  // Joins the finished threads and takes the result of the upscale under way once it finished;
  // nothing while it runs or when it could not be made (logged).
  [[nodiscard]] std::optional<UpscaledScenery> poll();
  // Waits, at most `timeout`, for the upscale under way to finish. Returns whether it finished.
  bool wait(std::chrono::milliseconds timeout) const;

private:
  struct Job;
  struct Work {
    std::shared_ptr<Job> job;
    std::jthread thread;
  };

  std::shared_ptr<Job> job_;
  std::vector<Work> work_;
};

} // namespace dwe::render
