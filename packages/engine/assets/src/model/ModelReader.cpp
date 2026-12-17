#include "model/ModelReader.hpp"

#include <CoreMath.hpp>

#include <cgltf.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "model/GltfFields.hpp"

namespace dwe::assets {

namespace {

constexpr std::size_t MaxJoints = std::numeric_limits<std::uint16_t>::max();

core::Result<void> readNode(const cgltf_data& data, cgltf_size i, ModelNode& out) {
  const cgltf_node& node = data.nodes[i];
  out.name = node.name != nullptr ? node.name : "";
  if (node.parent != nullptr) {
    out.parent = indexIn(node.parent, data.nodes);
  }
  if (node.has_matrix != 0) {
    return core::fail(std::format("node {} has a matrix: only translation, rotation and scale are "
                                  "supported",
                                  i));
  }
  const auto finite = [](const auto& values) {
    return std::ranges::all_of(values, [](float v) { return std::isfinite(v); });
  };
  if (!finite(node.translation) || !finite(node.rotation) || !finite(node.scale)) {
    return core::fail(std::format("node {} has a transform that is not a finite number", i));
  }
  if (node.has_translation != 0) {
    out.rest.translation = {node.translation[0], node.translation[1], node.translation[2]};
  }
  if (node.has_rotation != 0) {
    const glm::quat q{node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]};
    const float length = glm::length(q);
    if (!std::isfinite(length) || length < 0.5F) {
      return core::fail(std::format("node {} has a rotation that is not a unit quaternion", i));
    }
    out.rest.rotation = q / length;
  }
  if (node.has_scale != 0) {
    out.rest.scale = {node.scale[0], node.scale[1], node.scale[2]};
  }
  return {};
}

// Parents first: walk down from the roots. cgltf_validate has already refused cycles.
core::Result<void> orderNodes(const cgltf_data& data, ModelData& model) {
  for (cgltf_size i = 0; i < data.nodes_count; ++i) {
    if (data.nodes[i].parent == nullptr) {
      model.nodeOrder.push_back(static_cast<std::uint32_t>(i));
    }
  }
  for (std::size_t at = 0; at < model.nodeOrder.size(); ++at) {
    const cgltf_node& node = data.nodes[model.nodeOrder[at]];
    for (cgltf_size c = 0; c < node.children_count; ++c) {
      model.nodeOrder.push_back(indexIn(node.children[c], data.nodes));
    }
  }
  if (model.nodeOrder.size() != data.nodes_count) {
    return core::fail("the node hierarchy is not a forest");
  }
  return {};
}

core::Result<void> readNodes(const cgltf_data& data, ModelData& model) {
  model.nodes.resize(data.nodes_count);
  for (cgltf_size i = 0; i < data.nodes_count; ++i) {
    if (auto result = readNode(data, i, model.nodes[i]); !result) {
      return result;
    }
  }
  return orderNodes(data, model);
}

core::Result<void> readInverseBindMatrices(const cgltf_skin& skin, ModelSkin& out) {
  out.inverseBindMatrices.assign(skin.joints_count, glm::mat4{1.0F});
  const cgltf_accessor* accessor = skin.inverse_bind_matrices;
  if (accessor == nullptr) {
    return {};
  }
  if (accessor->type != cgltf_type_mat4 || accessor->count != skin.joints_count) {
    return core::fail("the skin's inverse bind matrices must be one 4x4 matrix per joint");
  }
  if (accessor->is_sparse != 0 || accessor->buffer_view == nullptr ||
      accessor->buffer_view->buffer->data == nullptr) {
    return core::fail("the skin's inverse bind matrices have no buffer view");
  }
  for (cgltf_size j = 0; j < skin.joints_count; ++j) {
    std::array<float, 16> m{};
    if (cgltf_accessor_read_float(accessor, j, m.data(), m.size()) == 0 ||
        !std::ranges::all_of(m, [](float v) { return std::isfinite(v); })) {
      return core::fail(std::format("the skin's inverse bind matrix {} cannot be read", j));
    }
    out.inverseBindMatrices[j] = glm::make_mat4(m.data());
  }
  return {};
}

core::Result<void> readSkin(const cgltf_data& data, ModelData& model) {
  if (data.skins_count == 0) {
    return {};
  }
  const cgltf_skin& skin = data.skins[0];
  if (skin.joints_count == 0 || skin.joints_count > MaxJoints) {
    return core::fail(
        std::format("the skin has {} joints: it needs 1 to {}", skin.joints_count, MaxJoints));
  }
  ModelSkin out;
  for (cgltf_size j = 0; j < skin.joints_count; ++j) {
    out.joints.push_back(indexIn(skin.joints[j], data.nodes));
  }
  if (auto result = readInverseBindMatrices(skin, out); !result) {
    return result;
  }
  model.skin = std::move(out);
  return {};
}

} // namespace

core::Result<ModelData> readModelData(const cgltf_data& data) {
  if (data.nodes_count > MaxModelNodes) {
    return core::fail(std::format("{} nodes, more than {}", data.nodes_count, MaxModelNodes));
  }
  if (data.skins_count > 1) {
    return core::fail(std::format("{} skins: a model has at most one", data.skins_count));
  }
  using Step = core::Result<void> (*)(const cgltf_data&, ModelData&);
  constexpr std::array<Step, 6> Steps = {readNodes, readModelImages, readModelMaterials,
                                         readSkin,  readModelMeshes, readModelClips};
  ModelData model;
  for (const Step step : Steps) {
    if (auto result = step(data, model); !result) {
      return std::unexpected{result.error()};
    }
  }
  return model;
}

} // namespace dwe::assets
