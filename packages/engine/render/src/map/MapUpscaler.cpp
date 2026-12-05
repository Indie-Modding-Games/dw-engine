#include <CoreLog.hpp>

#include <map/MapUpscaler.hpp>

#include <atomic>
#include <cstring>
#include <stop_token>
#include <utility>

namespace dwe::render {

// An upscale of the background on its thread: its result, set before finished.
struct MapUpscaler::Job {
  std::optional<UpscaledScenery> result;
  // Whether it came from the cache, and how long it took.
  bool fromCache = false;
  double milliseconds = 0.0;
  std::atomic<bool> finished{false};
};

namespace {

// The upscaler's version in the background cache keys: change it when its output changes.
constexpr std::uint32_t SceneryUpscaleVersion = 1;

using Palettes = std::vector<std::vector<assets::PaletteColor>>;

UpscaleKey keyOf(const assets::IndexedImage& background, const Palettes& palettes,
                 const UpscaleOptions& options) {
  UpscaleKey key;
  key.add(SceneryUpscaleVersion)
      .add(background.width)
      .add(background.height)
      .add(options.dither)
      .add(options.sharpen);
  key.add(std::as_bytes(std::span{background.indices}));
  for (const std::vector<assets::PaletteColor>& palette : palettes) {
    key.add(std::as_bytes(std::span{palette}));
  }
  return key;
}

// The doubled variants kept in the cache as one block of texels, variant after variant.
std::optional<UpscaledScenery> cachedScenery(const UpscaleCache& cache, const UpscaleKey& key,
                                             const assets::IndexedImage& background,
                                             std::size_t variants) {
  const std::size_t variantTexels =
      std::size_t{background.width} * 2 * std::size_t{background.height} * 2;
  const std::size_t variantBytes = variantTexels * sizeof(assets::PaletteColor);
  auto kept = cache.load(key.value(), variantBytes * variants);
  if (!kept) {
    return std::nullopt;
  }
  UpscaledScenery scenery{.width = background.width * 2,
                          .height = background.height * 2,
                          .scale = 2,
                          .shift = 0.0F,
                          .variants = {}};
  for (std::size_t variant = 0; variant < variants; ++variant) {
    std::vector<assets::PaletteColor>& texels = scenery.variants.emplace_back(variantTexels);
    std::memcpy(texels.data(), kept->data() + (variant * variantBytes), variantBytes);
  }
  return scenery;
}

void storeScenery(const UpscaleCache& cache, const UpscaleKey& key,
                  const UpscaledScenery& scenery) {
  std::vector<std::byte> data;
  data.reserve(scenery.variants.size() * scenery.variants.front().size() *
               sizeof(assets::PaletteColor));
  for (const std::vector<assets::PaletteColor>& texels : scenery.variants) {
    const auto view = std::as_bytes(std::span{texels});
    data.insert(data.end(), view.begin(), view.end());
  }
  cache.store(key.value(), data);
}

// The background doubled in every variant, from the cache or made (and kept there); nothing when
// cancelled.
std::optional<UpscaledScenery> upscaledBackground(const assets::IndexedImage& background,
                                                  const Palettes& palettes,
                                                  const UpscaleCache* cache,
                                                  const std::stop_token& stop, bool& fromCache) {
  const UpscaleOptions options;
  const UpscaleKey key = keyOf(background, palettes, options);
  if (cache != nullptr) {
    if (auto kept = cachedScenery(*cache, key, background, palettes.size())) {
      fromCache = true;
      return kept;
    }
  }
  if (stop.stop_requested()) {
    return std::nullopt;
  }
  UpscaledScenery scenery =
      upscaleScenery(background.width, background.height, background.indices, palettes, options);
  if (stop.stop_requested() || scenery.variants.size() != palettes.size()) {
    return std::nullopt;
  }
  if (cache != nullptr) {
    storeScenery(*cache, key, scenery);
  }
  return scenery;
}

} // namespace

void MapUpscaler::start(const assets::IndexedImage& background,
                        std::span<const std::vector<assets::PaletteColor>> palettes,
                        std::shared_ptr<const UpscaleCache> cache) {
  cancel();
  auto job = std::make_shared<Job>();
  std::jthread thread{[job, cache = std::move(cache), background,
                       palettes = Palettes(palettes.begin(), palettes.end())](
                          const std::stop_token& stop) {
    const auto start = std::chrono::steady_clock::now();
    job->result = upscaledBackground(background, palettes, cache.get(), stop, job->fromCache);
    job->milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    job->finished.store(true, std::memory_order_release);
  }};
  job_ = job;
  work_.push_back({.job = std::move(job), .thread = std::move(thread)});
}

void MapUpscaler::cancel() {
  if (!job_) {
    return;
  }
  for (Work& work : work_) {
    if (work.job == job_) {
      work.thread.request_stop();
    }
  }
  job_.reset();
}

std::optional<UpscaledScenery> MapUpscaler::poll() {
  // Finished threads are joined at once (cancelled ones too).
  std::erase_if(work_, [this](const Work& work) {
    return work.job != job_ && work.job->finished.load(std::memory_order_acquire);
  });
  if (!job_ || !job_->finished.load(std::memory_order_acquire)) {
    return std::nullopt;
  }
  std::optional<UpscaledScenery> result = std::move(job_->result);
  if (result) {
    core::logInfo("map: upscaled background {}x{} in {} variants, {} in {:.0f} ms", result->width,
                  result->height, result->variants.size(),
                  job_->fromCache ? "from the cache" : "made", job_->milliseconds);
  } else {
    core::logWarning("map: the upscaled background could not be made; HD scenery stays smooth");
  }
  job_.reset();
  std::erase_if(
      work_, [](const Work& work) { return work.job->finished.load(std::memory_order_acquire); });
  return result;
}

bool MapUpscaler::wait(std::chrono::milliseconds timeout) const {
  if (!job_) {
    return true;
  }
  const auto until = std::chrono::steady_clock::now() + timeout;
  while (!job_->finished.load(std::memory_order_acquire)) {
    if (std::chrono::steady_clock::now() >= until) {
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
  }
  return true;
}

} // namespace dwe::render
