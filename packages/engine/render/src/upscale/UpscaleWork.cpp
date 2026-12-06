#include <upscale/UpscaleWork.hpp>

#include <cstring>
#include <utility>

namespace dwe::render {

Work workOf(const FloatImage& image, const UpscaleGuide& guide) {
  Work work;
  work.width = image.width;
  work.height = image.height;
  work.channels = image.channels;
  work.stride = image.channels + GuidanceChannels;
  const std::size_t pixels = static_cast<std::size_t>(image.width) * image.height;
  work.values.resize(pixels * work.stride);
  for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
    std::memcpy(work.values.data() + (pixel * work.stride),
                image.values.data() + (pixel * image.channels), image.channels * sizeof(float));
    std::memcpy(work.values.data() + (pixel * work.stride) + image.channels,
                guide.guidance.values.data() + (pixel * GuidanceChannels),
                GuidanceChannels * sizeof(float));
  }
  work.classes = guide.classes;
  return work;
}

Doubled split(Work&& work) {
  Doubled out;
  const std::size_t pixels = static_cast<std::size_t>(work.width) * work.height;
  out.image = {.width = work.width, .height = work.height, .channels = work.channels, .values = {}};
  out.image.values.resize(pixels * work.channels);
  out.guide.guidance = {
      .width = work.width, .height = work.height, .channels = GuidanceChannels, .values = {}};
  out.guide.guidance.values.resize(pixels * GuidanceChannels);
  for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
    std::memcpy(out.image.values.data() + (pixel * work.channels),
                work.values.data() + (pixel * work.stride), work.channels * sizeof(float));
    std::memcpy(out.guide.guidance.values.data() + (pixel * GuidanceChannels),
                work.values.data() + (pixel * work.stride) + work.channels,
                GuidanceChannels * sizeof(float));
  }
  out.guide.classes = std::move(work.classes);
  return out;
}

} // namespace dwe::render
