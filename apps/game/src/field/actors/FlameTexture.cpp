#include "field/actors/FlameTexture.hpp"

#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/yaml.hpp>

#include <charconv>
#include <format>
#include <string>
#include <utility>

namespace dwe::app {

namespace {

constexpr std::string_view FlameLeaf = "/flame";
constexpr std::string_view WidthKey = "width";
constexpr std::string_view ModelLeaf = "/model";

constexpr std::size_t BytesPerTexel = 4;

} // namespace

FlameWidths FlameWidths::load(const assets::VirtualFileSystem& files) {
  FlameWidths widths;
  const std::string prefix = std::format("{}/", assets::SpeciesFolder);
  for (const assets::AssetId& id : files.ids()) {
    const std::string_view text = id.str();
    if (!text.starts_with(prefix) || !text.ends_with(FlameLeaf)) {
      continue;
    }
    const auto width =
        files.read(id)
            .and_then([](const std::vector<std::byte>& bytes) {
              return core::parseYaml(
                  std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
            })
            .and_then([&id](const core::YamlNode& root) -> core::Result<std::uint32_t> {
              const core::YamlNode* node = root.find(WidthKey);
              std::uint32_t value = 0;
              if (node == nullptr || !node->isScalar() ||
                  std::from_chars(node->text().data(), node->text().data() + node->text().size(),
                                  value)
                          .ec != std::errc{}) {
                return core::fail(std::format("{}: no width", id.str()));
              }
              return value;
            });
    if (!width) {
      core::logWarning("field: flame strip: {}", width.error().message);
      continue;
    }
    widths.add(std::string{text.substr(0, text.size() - FlameLeaf.size())}, *width);
  }
  return widths;
}

void FlameWidths::add(std::string folder, std::uint32_t width) {
  widths_.insert_or_assign(std::move(folder), width);
}

std::optional<std::uint32_t> FlameWidths::of(std::string_view model) const {
  if (!model.ends_with(ModelLeaf)) {
    return std::nullopt;
  }
  const auto found = widths_.find(model.substr(0, model.size() - ModelLeaf.size()));
  return found != widths_.end() ? std::optional{found->second} : std::nullopt;
}

std::optional<std::uint32_t> flameStripFrame(std::uint64_t frame) {
  if (frame % 2 != 0) {
    return std::nullopt;
  }
  if (frame % 6 == 0) {
    return 2U;
  }
  return frame % 4 == 0 ? 1U : 0U;
}

std::vector<std::byte> flameStripPixels(const assets::Image& image, std::uint32_t width,
                                        std::uint32_t strip) {
  const std::size_t top = static_cast<std::size_t>(strip + 1) * FlameStripRows;
  if (width > image.width || top + FlameStripRows > image.height ||
      image.pixels.size() < std::size_t{image.width} * image.height * BytesPerTexel) {
    return {};
  }
  std::vector<std::byte> pixels;
  pixels.reserve(std::size_t{width} * FlameStripRows * BytesPerTexel);
  for (std::size_t row = top; row < top + FlameStripRows; ++row) {
    const auto first =
        image.pixels.begin() + static_cast<std::ptrdiff_t>(row * image.width * BytesPerTexel);
    pixels.insert(pixels.end(), first,
                  first + static_cast<std::ptrdiff_t>(std::size_t{width} * BytesPerTexel));
  }
  return pixels;
}

} // namespace dwe::app
