#include <AssetsImage.hpp>
#include <AssetsImagePalettes.hpp>
#include <AssetsPngOnlyImages.hpp>
#include <AssetsWebp.hpp>
#include <CoreMessage.hpp>
#include <IndexedImage.hpp>

#include <algorithm>

#include "messages.hpp"

namespace dwe::assets {

namespace {

constexpr std::string_view PngExtension = "png";
constexpr std::string_view WebpExtension = "webp";

std::string_view readingName(PngReading reading) {
  return reading == PngReading::Indexed ? messages::IndexedReadingName
                                        : messages::ExactPixelsReadingName;
}

} // namespace

std::optional<PngReading> pngReadingOf(const AssetId& id, const core::YamlNode* /*meta*/) {
  if (id.str().ends_with(ImageMetaSuffix)) {
    return std::nullopt;
  }
  const auto kind = std::ranges::find_if(PngOnlyImages, [&id](const PngOnlyImage& image) {
    return matchesIdPattern(image.pattern, id);
  });
  return kind == PngOnlyImages.end() ? std::nullopt : std::optional{kind->reading};
}

bool paletteChosenAtRuntime(const core::YamlNode& meta) {
  if (const core::YamlNode* palettes = meta.find("palettes");
      palettes != nullptr && palettes->isSequence() && palettes->items().size() > 1) {
    return true;
  }
  const core::YamlNode* source = meta.find("source");
  return meta.find("clut_rect") != nullptr && source != nullptr && source->isScalar() &&
         (source->text().ends_with(".MAP") || source->text().ends_with(".map"));
}

core::Result<void> openPngOnlyImage(PngReading reading, std::string_view extension,
                                    std::span<const std::byte> bytes) {
  const bool webp = reading == PngReading::Picture && extension == WebpExtension;
  if (extension != PngExtension && !webp) {
    return core::fail(
        core::formatMessage(messages::PngOnlyImageNotPng, readingName(reading), extension));
  }
  if (reading == PngReading::Indexed) {
    if (auto image = decodeIndexedPng(bytes); !image) {
      return core::fail(
          core::formatMessage(messages::PngOnlyImageNotIndexed, image.error().message));
    }
    return {};
  }
  if (auto image = webp ? decodeWebp(bytes) : decodePng(bytes); !image) {
    return core::fail(core::formatMessage(messages::PngOnlyImageUnreadable, image.error().message));
  }
  return {};
}

} // namespace dwe::assets
