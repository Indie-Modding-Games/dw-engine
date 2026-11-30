#include <dwe/assets/file_system.hpp>
#include <dwe/content/picked_image.hpp>
#include <dwe/core/message.hpp>
#include <dwe/platform/file_copy.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "../messages.hpp"
#include "../text.hpp"
#include "cue_sheet_writer.hpp"
#include "disc_image.hpp"
#include "image_kind.hpp"

namespace dwe::content {
namespace {

constexpr char PercentEscape = '%';
constexpr std::size_t PercentEscapeDigits = 2;
constexpr int HexBase = 16;

struct ExtensionRule {
  std::string_view extension;
  ImageKind kind;
};

constexpr std::array ExtensionRules{
    ExtensionRule{.extension = disc_image::CueExtension, .kind = ImageKind::RefusedCue},
    ExtensionRule{.extension = disc_image::IsoExtension, .kind = ImageKind::Iso},
};

// "%20" and the like in an address, as the characters they stand for.
std::string percentDecoded(std::string_view text) {
  std::string decoded;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const std::string_view hex =
        text[i] == PercentEscape ? text.substr(i + 1, PercentEscapeDigits) : std::string_view{};
    unsigned value = 0;
    if (hex.size() == PercentEscapeDigits &&
        std::from_chars(hex.data(), hex.data() + hex.size(), value, HexBase).ptr ==
            hex.data() + hex.size()) {
      decoded.push_back(static_cast<char>(value));
      i += PercentEscapeDigits;
    } else {
      decoded.push_back(text[i]);
    }
  }
  return decoded;
}

std::string lowerExtension(std::string_view name) {
  const std::size_t dot = name.rfind('.');
  return dot == std::string_view::npos ? std::string{} : lowerCase(name.substr(dot));
}

std::optional<ImageKind> kindByExtension(std::string_view extension) {
  const auto rule = std::ranges::find(ExtensionRules, extension, &ExtensionRule::extension);
  return rule == ExtensionRules.end() ? std::nullopt : std::optional{rule->kind};
}

// A size that is whole cooked sectors but not whole raw ones is an .iso, whatever its name.
ImageKind kindBySize(std::uintmax_t size) {
  const bool cooked =
      size % disc_image::RawSectorSize != 0 && size % disc_image::CookedSectorSize == 0;
  return cooked ? ImageKind::Iso : ImageKind::RawBin;
}

std::unexpected<PickedImageFailure> failure(std::string message) {
  return std::unexpected{PickedImageFailure{.problem = PickedImageProblem::CannotStage,
                                            .message = std::move(message)}};
}

std::expected<std::filesystem::path, PickedImageFailure> handOver(const std::filesystem::path& copy,
                                                                  ImageKind kind) {
  if (kind == ImageKind::RawBin) {
    auto sheet = writeRawImageCueSheet(copy);
    if (!sheet) {
      return failure(sheet.error().message);
    }
    return *sheet;
  }
  std::filesystem::path iso = copy.parent_path() / disc_image::StagedIsoName;
  std::error_code error;
  std::filesystem::rename(copy, iso, error);
  if (error) {
    return failure(core::formatMessage(messages::CannotRenameStagedImage, error.message()));
  }
  return iso;
}

} // namespace

std::expected<std::filesystem::path, PickedImageFailure>
stagePickedImage(const std::filesystem::path& image, const std::filesystem::path& work) {
  const std::string address = assets::pathText(image);
  if (!address.starts_with(disc_image::ContentAddressScheme)) {
    return image;
  }
  const std::string decoded = percentDecoded(address);
  const std::optional<ImageKind> named =
      kindByExtension(lowerExtension(decoded.substr(decoded.rfind('/') + 1)));
  if (named == ImageKind::RefusedCue) {
    return std::unexpected{PickedImageFailure{.problem = PickedImageProblem::CueNeedsBin,
                                              .message = std::string{messages::CueNeedsBin}}};
  }
  std::error_code error;
  std::filesystem::remove_all(work, error);
  const std::filesystem::path copy = work / disc_image::StagedBinName;
  if (auto copied = platform::copyToFile(address, copy); !copied) {
    return failure(copied.error().message);
  }
  return handOver(copy, named.value_or(kindBySize(std::filesystem::file_size(copy, error))));
}

} // namespace dwe::content
