#include "images/ImageReplacement.hpp"

#include <AssetsImageReplacement.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>

#include <string>
#include <utility>

#include "messages.hpp"

namespace dwe::ui {

std::optional<Replacement> findReplacement(const assets::VirtualFileSystem& files,
                                           const ImageReference& reference) {
  auto id = assets::paletteImageId(reference.asset, reference.palette.value_or(0));
  const assets::AssetSource* source = id ? files.resolve(*id) : nullptr;
  if (source == nullptr) {
    return std::nullopt;
  }
  ImageReference replacement{.asset = std::move(*id),
                             .palette = std::nullopt,
                             .tone = reference.tone,
                             .smooth = reference.smooth};
  const auto unusable = [&](const std::string& reason) {
    core::logWarning("{}",
                     core::formatMessage(messages::ReplacementUnusable, replacement.asset.str(),
                                         source->packId, reference.asset.str(), reason));
    return std::nullopt;
  };
  auto original = originalSize(files, reference.asset);
  if (!original) {
    return unusable(original.error().message);
  }
  auto file = readImageFile(files, replacement);
  auto size = file ? headerSize(replacement, *file)
                   : core::Result<ImageSize>{std::unexpected{file.error()}};
  if (!size) {
    return unusable(size.error().message);
  }
  if (!assets::replacementScale(original->width, original->height, size->width, size->height)) {
    core::logWarning("{}", core::formatMessage(messages::ReplacementWrongSize,
                                               replacement.asset.str(), source->packId, size->width,
                                               size->height, original->width, original->height,
                                               assets::MaxReplacementScale, reference.asset.str()));
    return std::nullopt;
  }
  return Replacement{
      .reference = std::move(replacement), .file = std::move(*file), .size = *original};
}

} // namespace dwe::ui
