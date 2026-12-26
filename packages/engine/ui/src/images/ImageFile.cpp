#include "images/ImageFile.hpp"

#include <AssetId.hpp>
#include <AssetsImagePalettes.hpp>
#include <AssetsTexture.hpp>
#include <AssetsWebp.hpp>
#include <CoreMessage.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "messages.hpp"

namespace dwe::ui {

namespace {

// dwx cook writes an indexed image with a single palette as a KTX2 with its colours in place.
bool asksForOnlyPalette(const assets::VirtualFileSystem& files, const ImageReference& reference) {
  const auto metaId =
      assets::AssetId::parse(reference.asset.str() + std::string{assets::ImageMetaSuffix});
  if (reference.palette != std::size_t{0} || !metaId) {
    return false;
  }
  const auto meta = files.read(*metaId);
  if (!meta) {
    return false;
  }
  const auto palettes = assets::parseImagePalettes(
      std::string_view{reinterpret_cast<const char*>(meta->data()), meta->size()});
  return palettes && palettes->size() == 1;
}

} // namespace

core::Result<ImageFile> readImageFile(const assets::VirtualFileSystem& files,
                                      const ImageReference& reference) {
  const assets::AssetSource* source = files.resolve(reference.asset);
  if (source == nullptr) {
    return core::fail(core::formatMessage(messages::NoImage, reference.asset.str()));
  }
  std::string extension = assets::pathText(source->file.extension());
  if (extension != PngExtension && extension != Ktx2Extension && extension != WebpExtension) {
    return core::fail(core::formatMessage(messages::NotAnImage, reference.asset.str(), extension));
  }
  // A KTX2 has no palettes to pick from: only an image with a single one still has its colours.
  if (reference.palette && extension != PngExtension && !asksForOnlyPalette(files, reference)) {
    return core::fail(
        core::formatMessage(messages::PaletteNeedsPng, reference.asset.str(), extension));
  }
  auto size = files.size(reference.asset);
  if (!size) {
    return std::unexpected{size.error()};
  }
  if (*size > MaxUiImageFileBytes) {
    return core::fail(core::formatMessage(messages::ImageFileTooLarge, reference.asset.str(), *size,
                                          MaxUiImageFileBytes));
  }
  auto bytes = files.read(reference.asset);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return ImageFile{.bytes = std::move(*bytes), .extension = std::move(extension)};
}

core::Result<ImageSize> headerSize(const ImageReference& reference, const ImageFile& file) {
  ImageSize size;
  std::optional<assets::Ktx2Header> ktx2;
  if (file.extension == PngExtension) {
    auto header = assets::inspectPng(file.bytes);
    if (!header) {
      return std::unexpected{header.error()};
    }
    size = {.width = header->width, .height = header->height};
  } else if (file.extension == WebpExtension) {
    auto header = assets::inspectWebp(file.bytes);
    if (!header) {
      return std::unexpected{header.error()};
    }
    size = {.width = header->width, .height = header->height};
  } else {
    auto header = assets::inspectKtx2(file.bytes);
    if (!header) {
      return std::unexpected{header.error()};
    }
    size = {.width = header->width, .height = header->height};
    ktx2 = std::move(*header);
  }
  if (size.width > MaxUiImageSide || size.height > MaxUiImageSide) {
    return core::fail(core::formatMessage(messages::ImageTooLarge, reference.asset.str(),
                                          size.width, size.height, MaxUiImageSide));
  }
  if (ktx2) {
    auto usable = assets::checkPlain2dKtx2(*ktx2, MaxUiImageSide);
    if (usable) {
      usable = checkUiImageBudget(*ktx2);
    }
    if (!usable) {
      return core::fail(core::formatMessage(messages::ImageUnusable, reference.asset.str(),
                                            usable.error().message));
    }
  }
  return size;
}

core::Result<ImageSize> originalSize(const assets::VirtualFileSystem& files,
                                     const assets::AssetId& image) {
  const std::span<const assets::AssetSource> sources = files.sources(image);
  if (sources.empty()) {
    return core::fail(core::formatMessage(messages::NoImage, image.str()));
  }
  auto bytes = files.read(sources.front());
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  if (auto png = assets::inspectPng(*bytes)) {
    return ImageSize{.width = png->width, .height = png->height};
  }
  if (auto webp = assets::inspectWebp(*bytes)) {
    return ImageSize{.width = webp->width, .height = webp->height};
  }
  auto ktx2 = assets::inspectKtx2(*bytes);
  if (!ktx2) {
    return std::unexpected{ktx2.error()};
  }
  return ImageSize{.width = ktx2->width, .height = ktx2->height};
}

std::uint32_t pixelsPerOriginalPixel(const assets::VirtualFileSystem& files,
                                     const assets::AssetId& image, std::uint32_t width) {
  auto original = originalSize(files, image);
  if (!original || original->width == 0 || width < original->width) {
    return 1;
  }
  return width / original->width;
}

} // namespace dwe::ui
