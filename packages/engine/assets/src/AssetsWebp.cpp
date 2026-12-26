#include <AssetsWebp.hpp>
#include <CoreMessage.hpp>

#include <webp/decode.h>

#include <algorithm>
#include <string>
#include <string_view>

#include "messages.hpp"

namespace dwe::assets {

namespace {

constexpr std::size_t RiffHeaderSize = 12;
constexpr std::size_t RiffSizeOffset = 4;
constexpr std::size_t FormatOffset = 8;
constexpr std::size_t TagSize = 4;

const std::uint8_t* data(std::span<const std::byte> bytes) {
  return reinterpret_cast<const std::uint8_t*>(bytes.data());
}

bool hasTag(std::span<const std::byte> bytes, std::size_t offset, std::string_view tag) {
  return std::ranges::equal(bytes.subspan(offset, TagSize), std::as_bytes(std::span{tag}));
}

// The size of the file its RIFF header gives, the header's own first eight bytes included.
std::uint64_t riffSize(std::span<const std::byte> webp) {
  std::uint64_t size = 0;
  for (std::size_t i = 0; i < TagSize; ++i) {
    size |= std::to_integer<std::uint64_t>(webp[RiffSizeOffset + i]) << (8 * i);
  }
  return size + FormatOffset;
}

std::string_view reasonOf(VP8StatusCode status) {
  switch (status) {
  case VP8_STATUS_OUT_OF_MEMORY:
    return "out of memory";
  case VP8_STATUS_BITSTREAM_ERROR:
    return "its data is corrupt";
  case VP8_STATUS_UNSUPPORTED_FEATURE:
    return "it uses a feature that is not supported";
  case VP8_STATUS_SUSPENDED:
  case VP8_STATUS_NOT_ENOUGH_DATA:
    return "its data ends early";
  default:
    return "it cannot be read";
  }
}

} // namespace

bool isWebp(std::span<const std::byte> bytes) {
  return bytes.size() >= RiffHeaderSize && hasTag(bytes, 0, "RIFF") &&
         hasTag(bytes, FormatOffset, "WEBP");
}

core::Result<WebpHeader> inspectWebp(std::span<const std::byte> webp) {
  if (!isWebp(webp)) {
    return core::fail(std::string{messages::NotAWebp});
  }
  if (const std::uint64_t size = riffSize(webp); size > webp.size()) {
    return core::fail(core::formatMessage(messages::WebpTruncated, webp.size(), size));
  }
  WebPBitstreamFeatures features;
  if (const VP8StatusCode status = WebPGetFeatures(data(webp), webp.size(), &features);
      status != VP8_STATUS_OK) {
    return core::fail(core::formatMessage(messages::WebpUnreadable, reasonOf(status)));
  }
  if (features.has_animation != 0) {
    return core::fail(std::string{messages::WebpAnimated});
  }
  const WebpHeader header{.width = static_cast<std::uint32_t>(features.width),
                          .height = static_cast<std::uint32_t>(features.height),
                          .alpha = features.has_alpha != 0};
  if (header.width > MaxImageSide || header.height > MaxImageSide ||
      std::uint64_t{header.width} * header.height > MaxWebpPixels) {
    return core::fail(core::formatMessage(messages::WebpTooLarge, header.width, header.height,
                                          MaxImageSide, MaxWebpPixels));
  }
  return header;
}

core::Result<Image> decodeWebp(std::span<const std::byte> webp) {
  const auto header = inspectWebp(webp);
  if (!header) {
    return std::unexpected{header.error()};
  }
  Image image{.width = header->width, .height = header->height, .pixels = {}};
  const std::size_t stride = std::size_t{image.width} * 4;
  image.pixels.resize(stride * image.height);

  WebPDecoderConfig config;
  if (WebPInitDecoderConfig(&config) == 0) {
    return core::fail(core::formatMessage(messages::WebpUnreadable, "the library is another one"));
  }
  config.options.use_threads = 1;
  config.output.colorspace = MODE_RGBA;
  config.output.is_external_memory = 1;
  config.output.u.RGBA = {.rgba = reinterpret_cast<std::uint8_t*>(image.pixels.data()),
                          .stride = static_cast<int>(stride),
                          .size = image.pixels.size()};
  if (const VP8StatusCode status = WebPDecode(data(webp), webp.size(), &config);
      status != VP8_STATUS_OK) {
    return core::fail(core::formatMessage(messages::WebpUnreadable, reasonOf(status)));
  }
  return image;
}

core::Result<Image> decodePicture(std::span<const std::byte> bytes) {
  return isWebp(bytes) ? decodeWebp(bytes) : decodePng(bytes);
}

} // namespace dwe::assets
