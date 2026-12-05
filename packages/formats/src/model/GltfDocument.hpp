#pragma once

#include <CoreError.hpp>

#include <cgltf.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "GltfMath.hpp"
#include "GltfMesh.hpp"

namespace dwe::formats::model::gltf {

// The parts of the glTF document, by index, before they become cgltf's linked structures.
struct AccessorInfo {
  std::size_t view = 0;
  cgltf_component_type component = cgltf_component_type_invalid;
  cgltf_type type = cgltf_type_invalid;
  std::size_t count = 0;
  bool withBounds = false;
  std::array<float, 16> min{};
  std::array<float, 16> max{};
};

struct AttributeInfo {
  const char* name = nullptr;
  cgltf_attribute_type type = cgltf_attribute_type_invalid;
  std::size_t accessor = 0;
};

struct PrimitiveInfo {
  std::vector<AttributeInfo> attributes;
  std::size_t indices = 0;
  std::size_t material = 0;
};

struct ChannelInfo {
  std::size_t input = 0;
  std::size_t output = 0;
  std::size_t node = 0;
  cgltf_animation_path_type path = cgltf_animation_path_type_invalid;
};

struct AnimationInfo {
  std::string name;
  std::vector<ChannelInfo> channels;
  std::string extras;
};

struct NodeInfo {
  std::string name;
  std::vector<std::size_t> children;
  Vec3 translation{};
  Quat rotation = IdentityRotation;
  Vec3 scale{1.0, 1.0, 1.0};
};

// GLB chunks and buffer views start at multiples of 4 bytes.
inline constexpr std::size_t GlbAlignment = 4;

std::size_t componentCount(cgltf_type type);

struct Document {
  // Appends bytes to the binary chunk as a buffer view, aligned to 4 bytes.
  std::size_t addView(std::span<const std::byte> bytes);

  template <typename T>
  std::size_t addAccessor(const std::vector<T>& values, cgltf_component_type component,
                          cgltf_type type, bool withBounds) {
    const std::size_t width = componentCount(type);
    AccessorInfo info{.view = addView(std::as_bytes(std::span(values))),
                      .component = component,
                      .type = type,
                      .count = values.size() / width,
                      .withBounds = withBounds};
    if (withBounds) {
      for (std::size_t c = 0; c < width; ++c) {
        info.min[c] = std::numeric_limits<float>::max();
        info.max[c] = std::numeric_limits<float>::lowest();
      }
      for (std::size_t i = 0; i < values.size(); ++i) {
        info.min[i % width] = std::min(info.min[i % width], static_cast<float>(values[i]));
        info.max[i % width] = std::max(info.max[i % width], static_cast<float>(values[i]));
      }
    }
    accessors.push_back(info);
    return accessors.size() - 1;
  }

  std::size_t addIndices(const std::vector<std::uint32_t>& indices, std::uint32_t vertexCount);

  std::vector<std::byte> bin;
  std::vector<std::pair<std::size_t, std::size_t>> views; // offset, size
  std::vector<AccessorInfo> accessors;
  std::vector<PrimitiveInfo> primitives;
  std::vector<MaterialKey> materials;
  std::vector<std::optional<std::size_t>> materialImages;
  std::vector<std::string> materialExtras;
  std::vector<std::size_t> imageViews;
  std::vector<NodeInfo> nodes;
  std::size_t inverseBindMatrices = 0;
  std::vector<AnimationInfo> animations;
};

// Links the document into cgltf's structures, writes the JSON and wraps it with the binary chunk.
core::Result<std::vector<std::byte>> writeGlb(Document& document, std::size_t boneCount);

} // namespace dwe::formats::model::gltf
