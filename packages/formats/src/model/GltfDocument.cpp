#include "GltfDocument.hpp"

namespace dwe::formats::model::gltf {

std::size_t componentCount(cgltf_type type) {
  switch (type) {
  case cgltf_type_vec2:
    return 2;
  case cgltf_type_vec3:
    return 3;
  case cgltf_type_vec4:
    return 4;
  case cgltf_type_mat4:
    return 16;
  default:
    return 1;
  }
}

std::size_t Document::addView(std::span<const std::byte> bytes) {
  while (bin.size() % GlbAlignment != 0) {
    bin.push_back(std::byte{0});
  }
  views.emplace_back(bin.size(), bytes.size());
  bin.insert(bin.end(), bytes.begin(), bytes.end());
  return views.size() - 1;
}

std::size_t Document::addIndices(const std::vector<std::uint32_t>& indices,
                                 std::uint32_t vertexCount) {
  if (vertexCount <= std::numeric_limits<std::uint16_t>::max()) {
    std::vector<std::uint16_t> narrow(indices.size());
    std::ranges::transform(indices, narrow.begin(),
                           [](std::uint32_t i) { return static_cast<std::uint16_t>(i); });
    return addAccessor(narrow, cgltf_component_type_r_16u, cgltf_type_scalar, false);
  }
  return addAccessor(indices, cgltf_component_type_r_32u, cgltf_type_scalar, false);
}

} // namespace dwe::formats::model::gltf
