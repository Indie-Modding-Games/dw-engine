#include <AssetsImagePalettes.hpp>
#include <AssetsImageReplacement.hpp>
#include <AssetsTexture.hpp>
#include <AssetsWebp.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FileSystem.hpp>
#include <ImageReference.hpp>
#include <IndexedImage.hpp>
#include <PalettedImage.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "images/ImageFile.hpp"
#include "images/ImageReplacement.hpp"
#include "messages.hpp"

namespace dwe::ui {
namespace {

// The path without the extension of its last part.
std::string_view withoutExtension(std::string_view path) {
  const std::size_t slash = path.rfind('/');
  const std::size_t dot = path.rfind('.');
  if (dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash)) {
    return path.substr(0, dot);
  }
  return path;
}

core::Result<std::size_t> parsePalette(std::string_view text) {
  std::size_t palette = 0;
  const auto [last, error] = std::from_chars(text.data(), text.data() + text.size(), palette);
  if (text.empty() || error != std::errc{} || last != text.data() + text.size()) {
    return core::fail(core::formatMessage(messages::BadPaletteNumber, text));
  }
  return palette;
}

// What the options after an image's path ask for.
struct ImageOptions {
  std::optional<std::size_t> palette;
  ImageTone tone = ImageTone::Natural;
  bool smooth = false;
  bool mipmapped = false;
  std::uint32_t mirrorLeft = 0;
  std::uint32_t mirrorRight = 0;
};

// A count of mirrored columns: a whole number from 0 to MaxMirroredColumns.
core::Result<std::uint32_t> parseMirroredColumns(std::string_view text) {
  std::uint32_t columns = 0;
  const auto [last, error] = std::from_chars(text.data(), text.data() + text.size(), columns);
  if (text.empty() || error != std::errc{} || last != text.data() + text.size() ||
      columns > MaxMirroredColumns) {
    return core::fail(core::formatMessage(messages::BadMirroredColumns, text, MaxMirroredColumns));
  }
  return columns;
}

// Reads the options after an image's path:
// `palette=3&tone=grey&upscale=smooth&mirror_left=100&mirror_right=26`.
core::Result<ImageOptions> parseImageOptions(std::string_view options) {
  ImageOptions parsed;
  while (true) {
    const std::size_t end = options.find('&');
    const std::string_view option = options.substr(0, end);
    const std::size_t equals = option.find('=');
    const std::string_view name = option.substr(0, equals);
    const std::string_view value =
        equals == std::string_view::npos ? std::string_view{} : option.substr(equals + 1);
    if (equals != std::string_view::npos && name == PaletteOption) {
      auto number = parsePalette(value);
      if (!number) {
        return std::unexpected{number.error()};
      }
      parsed.palette = *number;
    } else if (equals != std::string_view::npos && name == ToneOption && value == GreyToneName) {
      parsed.tone = ImageTone::Grey;
    } else if (equals != std::string_view::npos && name == UpscaleOption &&
               value == SmoothUpscaleName) {
      parsed.smooth = true;
    } else if (equals != std::string_view::npos && name == DownscaleOption &&
               value == SmoothDownscaleName) {
      parsed.mipmapped = true;
    } else if (equals != std::string_view::npos &&
               (name == MirrorLeftOption || name == MirrorRightOption)) {
      auto columns = parseMirroredColumns(value);
      if (!columns) {
        return std::unexpected{columns.error()};
      }
      (name == MirrorLeftOption ? parsed.mirrorLeft : parsed.mirrorRight) = *columns;
    } else {
      return core::fail(core::formatMessage(messages::BadImageOption, option));
    }
    if (end == std::string_view::npos) {
      return parsed;
    }
    options.remove_prefix(end + 1);
  }
}

core::Result<assets::Image> decodeKtx2Image(std::span<const std::byte> bytes) {
  auto texture = assets::decodeKtx2(bytes, assets::TexelEncoding::Rgba8);
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  return assets::Image{.width = texture->width,
                       .height = texture->height,
                       .pixels = std::move(texture->levels.front())};
}

// One palette of an indexed PNG, read from the image's metadata.
core::Result<assets::Image> applyMetaPalette(const assets::VirtualFileSystem& files,
                                             const ImageReference& reference,
                                             std::span<const std::byte> png) {
  const auto metaId =
      assets::AssetId::parse(reference.asset.str() + std::string{assets::ImageMetaSuffix});
  if (!metaId) {
    return std::unexpected{metaId.error()};
  }
  if (files.resolve(*metaId) == nullptr) {
    return core::fail(core::formatMessage(messages::NoImageMeta, reference.asset.str()));
  }
  const auto sheet = assets::decodePalettedImage(files, reference.asset, png);
  if (!sheet) {
    return std::unexpected{sheet.error()};
  }
  const std::size_t index = reference.palette.value_or(0);
  if (index >= sheet->palettes.size()) {
    return core::fail(core::formatMessage(messages::PaletteOutOfRange, reference.asset.str(), index,
                                          sheet->palettes.size()));
  }
  std::vector<assets::PaletteColor> colors;
  colors.reserve(sheet->palettes.at(index).size());
  for (const std::uint16_t color : sheet->palettes.at(index)) {
    colors.push_back(assets::imageColorFromOriginal(color));
  }
  return assets::applyPalette(sheet->indexed, colors);
}

} // namespace

core::Result<ImageReference> parseImageReference(std::string_view path) {
  while (path.starts_with('/')) {
    path.remove_prefix(1);
  }
  ImageOptions options;
  if (const std::size_t query = path.find('?'); query != std::string_view::npos) {
    auto parsed = parseImageOptions(path.substr(query + 1));
    if (!parsed) {
      return std::unexpected{parsed.error()};
    }
    options = *parsed;
    path = path.substr(0, query);
  }
  auto asset = assets::AssetId::parse(withoutExtension(path));
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  return ImageReference{.asset = std::move(*asset),
                        .palette = options.palette,
                        .tone = options.tone,
                        .smooth = options.smooth,
                        .mipmapped = options.mipmapped,
                        .mirrorLeft = options.mirrorLeft,
                        .mirrorRight = options.mirrorRight};
}

bool isPixelArt(const ImageReference& reference) {
  return reference.palette.has_value() && !reference.smooth;
}

std::uint32_t smoothDoublings(std::uint32_t width) {
  std::uint32_t doublings = 0;
  while (doublings < SmoothUpscaleMaxDoublings && width > 0 &&
         (width << doublings) < SmoothUpscaleWidth) {
    ++doublings;
  }
  return doublings;
}

std::string imageReferenceText(const ImageReference& reference) {
  std::string text = "/" + reference.asset.str();
  if (reference.palette) {
    text += std::string{PaletteQuery} + std::to_string(*reference.palette);
  }
  if (reference.tone == ImageTone::Grey) {
    text += reference.palette ? "&" : "?";
    text += std::string{ToneOption} + "=" + std::string{GreyToneName};
  }
  if (reference.smooth) {
    text += text.contains('?') ? "&" : "?";
    text += std::string{UpscaleOption} + "=" + std::string{SmoothUpscaleName};
  }
  if (reference.mipmapped) {
    text += text.contains('?') ? "&" : "?";
    text += std::string{DownscaleOption} + "=" + std::string{SmoothDownscaleName};
  }
  const auto addMirror = [&text](std::string_view option, std::uint32_t columns) {
    if (columns > 0) {
      text += text.contains('?') ? "&" : "?";
      text += std::string{option} + "=" + std::to_string(columns);
    }
  };
  addMirror(MirrorLeftOption, reference.mirrorLeft);
  addMirror(MirrorRightOption, reference.mirrorRight);
  return text;
}

assets::Image withMirroredSides(const assets::Image& image, std::uint32_t left,
                                std::uint32_t right) {
  const std::size_t row = std::size_t{image.width} * BytesPerRgbaPixel;
  if (image.width == 0 || image.height == 0 || image.pixels.size() != row * image.height ||
      (left == 0 && right == 0)) {
    return image;
  }
  left = std::min(left, image.width);
  right = std::min(right, image.width);
  assets::Image wide{.width = image.width + left + right, .height = image.height, .pixels = {}};
  const std::size_t wideRow = std::size_t{wide.width} * BytesPerRgbaPixel;
  wide.pixels.resize(wideRow * wide.height);
  const auto copyPixel = [&](std::size_t from, std::size_t to) {
    std::copy_n(image.pixels.begin() + static_cast<std::ptrdiff_t>(from), BytesPerRgbaPixel,
                wide.pixels.begin() + static_cast<std::ptrdiff_t>(to));
  };
  for (std::uint32_t y = 0; y < image.height; ++y) {
    const std::size_t source = y * row;
    const std::size_t target = y * wideRow;
    std::copy_n(image.pixels.begin() + static_cast<std::ptrdiff_t>(source), row,
                wide.pixels.begin() +
                    static_cast<std::ptrdiff_t>(target + (left * BytesPerRgbaPixel)));
    for (std::uint32_t column = 0; column < left; ++column) {
      copyPixel(source + (std::size_t{column} * BytesPerRgbaPixel),
                target + (std::size_t{left - 1 - column} * BytesPerRgbaPixel));
    }
    for (std::uint32_t column = 0; column < right; ++column) {
      copyPixel(source + (std::size_t{image.width - 1 - column} * BytesPerRgbaPixel),
                target + (std::size_t{left + image.width + column} * BytesPerRgbaPixel));
    }
  }
  return wide;
}

namespace {

// The size of an image as a reference draws it: wider by its mirrored sides.
ImageSize withMirroredWidth(const assets::VirtualFileSystem& files, const ImageReference& reference,
                            ImageSize size) {
  if (reference.mirrorLeft == 0 && reference.mirrorRight == 0) {
    return size;
  }
  const std::uint32_t scale = pixelsPerOriginalPixel(files, reference.asset, size.width);
  size.width += std::min(reference.mirrorLeft * scale, size.width) +
                std::min(reference.mirrorRight * scale, size.width);
  return size;
}

} // namespace

core::Result<void> checkUiImageBudget(const assets::Ktx2Header& header) {
  // Every level is transcoded, even though the UI keeps only the first.
  const std::uint64_t bytes = rgbaBytesOverLevels(header.width, header.height, header.levels);
  if (bytes > MaxUiImageBytes) {
    return core::fail(
        core::formatMessage(messages::UiImageOverBudget, bytes, header.levels, MaxUiImageBytes));
  }
  return {};
}

core::Result<ImageSize> imageSize(const assets::VirtualFileSystem& files,
                                  const ImageReference& reference) {
  if (std::optional<Replacement> replacement = findReplacement(files, reference)) {
    return withMirroredWidth(files, reference, replacement->size);
  }
  auto file = readImageFile(files, reference);
  if (!file) {
    return std::unexpected{file.error()};
  }
  auto size = headerSize(reference, *file);
  if (!size) {
    return std::unexpected{size.error()};
  }
  return withMirroredWidth(files, reference, *size);
}

void applyImageTone(assets::Image& image, ImageTone tone) {
  if (tone == ImageTone::Natural) {
    return;
  }
  for (std::size_t pixel = 0; pixel + 3 < image.pixels.size(); pixel += BytesPerRgbaPixel) {
    const auto grey = std::byte{greyToneOf(std::to_integer<std::uint8_t>(image.pixels[pixel]),
                                           std::to_integer<std::uint8_t>(image.pixels[pixel + 1]),
                                           std::to_integer<std::uint8_t>(image.pixels[pixel + 2]))};
    image.pixels[pixel] = grey;
    image.pixels[pixel + 1] = grey;
    image.pixels[pixel + 2] = grey;
  }
}

namespace {

core::Result<assets::Image> decodeImage(const assets::VirtualFileSystem& files,
                                        const ImageReference& reference, const ImageFile& file) {
  if (file.extension == Ktx2Extension) {
    return decodeKtx2Image(file.bytes);
  }
  if (file.extension == WebpExtension) {
    return assets::decodeWebp(file.bytes);
  }
  if (reference.palette) {
    return applyMetaPalette(files, reference, file.bytes);
  }
  return assets::decodePng(file.bytes);
}

// The pixels and their drawn size as a reference draws them: wider by the mirrored sides it asks
// for, as many of the image's pixels as the game's own image's pixels it names, and its drawn size
// as many more of its own.
DrawnImage withMirroredSidesIfAsked(const assets::VirtualFileSystem& files,
                                    const ImageReference& reference, assets::Image pixels,
                                    ImageSize size) {
  if (reference.mirrorLeft == 0 && reference.mirrorRight == 0) {
    return DrawnImage{.pixels = std::move(pixels), .size = size};
  }
  const std::uint32_t drawnScale = pixelsPerOriginalPixel(files, reference.asset, size.width);
  const std::uint32_t texels = size.width > 0 ? std::max(1U, pixels.width / size.width) : 1U;
  const std::uint32_t left = std::min(reference.mirrorLeft * drawnScale, size.width);
  const std::uint32_t right = std::min(reference.mirrorRight * drawnScale, size.width);
  return DrawnImage{.pixels = withMirroredSides(pixels, left * texels, right * texels),
                    .size = {.width = size.width + left + right, .height = size.height}};
}

} // namespace

core::Result<DrawnImage> loadDrawnImage(const assets::VirtualFileSystem& files,
                                        const ImageReference& reference) {
  if (std::optional<Replacement> replacement = findReplacement(files, reference)) {
    auto image = decodeImage(files, replacement->reference, replacement->file);
    if (image) {
      applyImageTone(*image, reference.tone);
      return withMirroredSidesIfAsked(files, reference, std::move(*image), replacement->size);
    }
    core::logWarning("{}", core::formatMessage(messages::ReplacementUnusable,
                                               replacement->reference.asset.str(),
                                               files.resolve(replacement->reference.asset)->packId,
                                               reference.asset.str(), image.error().message));
  }
  auto file = readImageFile(files, reference);
  if (!file) {
    return std::unexpected{file.error()};
  }
  // The header first, so an image too large for the UI is refused before its pixels are decoded.
  if (auto size = headerSize(reference, *file); !size) {
    return std::unexpected{size.error()};
  }
  auto image = decodeImage(files, reference, *file);
  if (!image) {
    return std::unexpected{image.error()};
  }
  applyImageTone(*image, reference.tone);
  const ImageSize size{.width = image->width, .height = image->height};
  return withMirroredSidesIfAsked(files, reference, std::move(*image), size);
}

core::Result<assets::Image> loadImage(const assets::VirtualFileSystem& files,
                                      const ImageReference& reference) {
  auto drawn = loadDrawnImage(files, reference);
  if (!drawn) {
    return std::unexpected{drawn.error()};
  }
  return std::move(drawn->pixels);
}

} // namespace dwe::ui
