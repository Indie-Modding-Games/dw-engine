#include "model/GltfFields.hpp"

#include <CoreYaml.hpp>

#include <cgltf.h>

#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace dwe::assets {

namespace {

using core::YamlNode;

template <typename T>
std::optional<T> parseNumber(std::string_view text) {
  T value{};
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

bool isFinite(glm::vec4 v) {
  return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.w);
}

// Whether the accessor's data can be read: it must lie in a buffer view (glTF lets an accessor
// without one stand for `count` zeros, which a hostile file could use to ask for any amount of
// memory) and not be sparse.
core::Result<void> checkReadable(const cgltf_accessor* accessor, std::string_view what) {
  const cgltf_size components = cgltf_num_components(accessor->type);
  if (components == 0 || components > 4 || accessor->is_sparse != 0) {
    return core::fail(std::format("{}: unsupported accessor layout", what));
  }
  if (accessor->buffer_view == nullptr || accessor->buffer_view->buffer->data == nullptr) {
    return core::fail(std::format("{}: the accessor has no buffer view", what));
  }
  return {};
}

} // namespace

core::Result<std::optional<YamlNode>> parseExtras(const cgltf_extras& extras,
                                                  std::string_view owner) {
  if (extras.data == nullptr) {
    return std::nullopt;
  }
  auto tree = core::parseYaml(extras.data);
  if (!tree) {
    return core::fail(
        std::format("{}: extras are not valid JSON: {}", owner, tree.error().message));
  }
  if (!tree->isMapping()) {
    return std::nullopt;
  }
  return std::optional<YamlNode>{std::move(*tree)};
}

core::Result<std::optional<std::uint32_t>> extrasNumber(const YamlNode& extras,
                                                        std::string_view key, std::uint32_t max,
                                                        std::string_view owner) {
  const YamlNode* node = extras.find(key);
  if (node == nullptr || (node->isScalar() && node->text() == "null")) {
    return std::nullopt;
  }
  const auto value = node->isScalar() ? parseNumber<std::uint32_t>(node->text()) : std::nullopt;
  if (!value || *value > max) {
    return core::fail(
        std::format("{}: extras.{} must be a whole number from 0 to {}", owner, key, max));
  }
  return value;
}

core::Result<std::optional<VramPoint>> extrasVram(const YamlNode& extras, std::string_view key,
                                                  std::string_view owner) {
  const YamlNode* node = extras.find(key);
  if (node == nullptr || (node->isScalar() && node->text() == "null")) {
    return std::nullopt;
  }
  if (node->isSequence() && node->items().size() == 2) {
    const auto x = parseNumber<std::uint32_t>(node->items()[0].text());
    const auto y = parseNumber<std::uint32_t>(node->items()[1].text());
    if (x && y) {
      return VramPoint{.x = *x, .y = *y};
    }
  }
  return core::fail(std::format("{}: extras.{} must be an [x, y] place in VRAM", owner, key));
}

core::Result<bool> extrasFlag(const YamlNode& extras, std::string_view key,
                              std::string_view owner) {
  const YamlNode* node = extras.find(key);
  if (node == nullptr) {
    return false;
  }
  if (node->isScalar() && (node->text() == "true" || node->text() == "false")) {
    return node->text() == "true";
  }
  return core::fail(std::format("{}: extras.{} must be true or false", owner, key));
}

core::Result<std::vector<glm::vec4>> readFloats(const cgltf_accessor* accessor,
                                                std::string_view what, glm::vec4 fill) {
  if (auto readable = checkReadable(accessor, what); !readable) {
    return std::unexpected{readable.error()};
  }
  const cgltf_size components = cgltf_num_components(accessor->type);
  std::vector<glm::vec4> values(accessor->count, fill);
  for (cgltf_size i = 0; i < accessor->count; ++i) {
    std::array<float, 4> read{fill.x, fill.y, fill.z, fill.w};
    if (cgltf_accessor_read_float(accessor, i, read.data(), components) == 0) {
      return core::fail(std::format("{}: cannot read element {}", what, i));
    }
    values[i] = glm::vec4{read[0], read[1], read[2], read[3]};
    if (!isFinite(values[i])) {
      return core::fail(std::format("{}: element {} is not a finite number", what, i));
    }
  }
  return values;
}

core::Result<std::vector<std::uint32_t>> readUints(const cgltf_accessor* accessor,
                                                   std::string_view what) {
  if (auto readable = checkReadable(accessor, what); !readable) {
    return std::unexpected{readable.error()};
  }
  const cgltf_size components = cgltf_num_components(accessor->type);
  std::vector<std::uint32_t> values(accessor->count * components);
  for (cgltf_size i = 0; i < accessor->count; ++i) {
    if (cgltf_accessor_read_uint(accessor, i, values.data() + (i * components), components) == 0) {
      return core::fail(std::format("{}: cannot read element {}", what, i));
    }
  }
  return values;
}

} // namespace dwe::assets
