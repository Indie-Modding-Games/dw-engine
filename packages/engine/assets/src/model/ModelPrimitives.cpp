#include <CoreMath.hpp>

#include <cgltf.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "model/GltfFields.hpp"
#include "model/ModelReader.hpp"

namespace dwe::assets {

namespace {

// How far the weights of a vertex may add up from 1 before the vertex is refused rather than
// normalised.
constexpr float WeightSumTolerance = 0.01F;

// The first set of each vertex attribute a primitive has, or nullptr.
struct PrimitiveAttributes {
  const cgltf_accessor* positions = nullptr;
  const cgltf_accessor* normals = nullptr;
  const cgltf_accessor* uvs = nullptr;
  const cgltf_accessor* colors = nullptr;
  const cgltf_accessor* joints = nullptr;
  const cgltf_accessor* weights = nullptr;
};

PrimitiveAttributes findAttributes(const cgltf_primitive& primitive) {
  PrimitiveAttributes found;
  for (cgltf_size a = 0; a < primitive.attributes_count; ++a) {
    const cgltf_attribute& attribute = primitive.attributes[a];
    if (attribute.index != 0) {
      continue;
    }
    switch (attribute.type) {
    case cgltf_attribute_type_position:
      found.positions = attribute.data;
      break;
    case cgltf_attribute_type_normal:
      found.normals = attribute.data;
      break;
    case cgltf_attribute_type_texcoord:
      found.uvs = attribute.data;
      break;
    case cgltf_attribute_type_color:
      found.colors = attribute.data;
      break;
    case cgltf_attribute_type_joints:
      found.joints = attribute.data;
      break;
    case cgltf_attribute_type_weights:
      found.weights = attribute.data;
      break;
    default:
      break;
    }
  }
  return found;
}

// Reads an accessor's values as floats and stores each in its vertex.
template <typename Store>
core::Result<void> storeFloats(const cgltf_accessor* accessor, const std::string& what,
                               glm::vec4 fill, ModelPrimitive& out, Store store) {
  auto values = readFloats(accessor, what, fill);
  if (!values) {
    return std::unexpected{values.error()};
  }
  for (std::size_t v = 0; v < out.vertices.size(); ++v) {
    store(out.vertices[v], (*values)[v]);
  }
  return {};
}

core::Result<void> readPositions(const cgltf_accessor& positions, const glm::mat4& transform,
                                 ModelPrimitive& out, const std::string& owner) {
  return storeFloats(&positions, owner + " POSITION", glm::vec4{0.0F, 0.0F, 0.0F, 1.0F}, out,
                     [&transform](ModelVertex& vertex, glm::vec4 value) {
                       vertex.position = glm::vec3{transform * value};
                     });
}

core::Result<void> readNormals(const cgltf_accessor* normals, const glm::mat4& transform,
                               ModelPrimitive& out, const std::string& owner) {
  if (normals == nullptr) {
    return {};
  }
  if (normals->type != cgltf_type_vec3) {
    return core::fail(std::format("{}: NORMAL must be VEC3", owner));
  }
  const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3{transform}));
  return storeFloats(normals, owner + " NORMAL", glm::vec4{0.0F}, out,
                     [&normalMatrix](ModelVertex& vertex, glm::vec4 value) {
                       const glm::vec3 normal = normalMatrix * glm::vec3{value};
                       const float length = glm::length(normal);
                       vertex.normal =
                           length > 0.0F ? normal / length : glm::vec3{0.0F, 1.0F, 0.0F};
                     });
}

core::Result<void> readUvs(const cgltf_accessor* uvs, ModelPrimitive& out,
                           const std::string& owner) {
  if (uvs == nullptr) {
    return {};
  }
  if (uvs->type != cgltf_type_vec2) {
    return core::fail(std::format("{}: TEXCOORD_0 must be VEC2", owner));
  }
  return storeFloats(uvs, owner + " TEXCOORD_0", glm::vec4{0.0F}, out,
                     [](ModelVertex& vertex, glm::vec4 value) { vertex.uv = glm::vec2{value}; });
}

core::Result<void> readColors(const cgltf_accessor* colors, ModelPrimitive& out,
                              const std::string& owner) {
  if (colors == nullptr) {
    return {};
  }
  if (colors->type != cgltf_type_vec3 && colors->type != cgltf_type_vec4) {
    return core::fail(std::format("{}: COLOR_0 must be VEC3 or VEC4", owner));
  }
  return storeFloats(colors, owner + " COLOR_0", glm::vec4{1.0F}, out,
                     [](ModelVertex& vertex, glm::vec4 value) { vertex.color = value; });
}

core::Result<void> readVertexSkinning(ModelVertex& vertex, std::size_t v, glm::vec4 w,
                                      std::span<const std::uint32_t> jointValues,
                                      std::size_t jointCount, const std::string& owner) {
  const float sum = w.x + w.y + w.z + w.w;
  if (w.x < 0.0F || w.y < 0.0F || w.z < 0.0F || w.w < 0.0F ||
      std::abs(sum - 1.0F) > WeightSumTolerance) {
    return core::fail(std::format("{}: the weights of vertex {} do not add up to 1", owner, v));
  }
  vertex.weights = w / sum;
  for (std::size_t k = 0; k < 4; ++k) {
    const std::uint32_t joint = jointValues[(v * 4) + k];
    if (joint >= jointCount) {
      return core::fail(
          std::format("{}: vertex {} uses joint {} of {}", owner, v, joint, jointCount));
    }
    vertex.joints[k] = static_cast<std::uint16_t>(joint);
  }
  return {};
}

core::Result<void> readSkinning(const cgltf_accessor& joints, const cgltf_accessor& weights,
                                std::size_t jointCount, ModelPrimitive& out,
                                const std::string& owner) {
  if (joints.type != cgltf_type_vec4 || weights.type != cgltf_type_vec4) {
    return core::fail(std::format("{}: JOINTS_0 and WEIGHTS_0 must be VEC4", owner));
  }
  auto jointValues = readUints(&joints, owner + " JOINTS_0");
  if (!jointValues) {
    return std::unexpected{jointValues.error()};
  }
  auto weightValues = readFloats(&weights, owner + " WEIGHTS_0");
  if (!weightValues) {
    return std::unexpected{weightValues.error()};
  }
  for (std::size_t v = 0; v < out.vertices.size(); ++v) {
    if (auto result = readVertexSkinning(out.vertices[v], v, (*weightValues)[v], *jointValues,
                                         jointCount, owner);
        !result) {
      return result;
    }
  }
  return {};
}

core::Result<void> checkTriangles(const ModelPrimitive& out, cgltf_size count,
                                  const std::string& owner) {
  if (out.indices.size() % 3 != 0) {
    return core::fail(
        std::format("{}: {} indices do not make whole triangles", owner, out.indices.size()));
  }
  if (std::ranges::any_of(out.indices, [count](std::uint32_t i) { return i >= count; })) {
    return core::fail(std::format("{}: an index is past its {} vertices", owner, count));
  }
  return {};
}

// Reads a model's primitives within the model's vertex and index budgets, adding a default
// material for the primitives without one.
class PrimitiveReader {
public:
  PrimitiveReader(const cgltf_data& data, ModelData& model) : data_(&data), model_(&model) {}

  core::Result<void> readMeshes();

private:
  core::Result<ModelPrimitive> readPrimitive(const cgltf_primitive& primitive,
                                             const glm::mat4& transform, const std::string& owner);
  core::Result<void> checkAttributes(const PrimitiveAttributes& attributes,
                                     const std::string& owner);
  core::Result<void> readVertices(const PrimitiveAttributes& attributes, const glm::mat4& transform,
                                  ModelPrimitive& out, const std::string& owner) const;
  core::Result<void> readIndices(const cgltf_primitive& primitive, ModelPrimitive& out,
                                 const std::string& owner) const;
  std::uint32_t defaultMaterial();

  const cgltf_data* data_;
  ModelData* model_;
  std::optional<std::uint32_t> defaultMaterial_;
  std::size_t vertexCount_ = 0;
  std::size_t indexCount_ = 0;
};

core::Result<void> PrimitiveReader::readMeshes() {
  std::vector<glm::mat4> world(data_->nodes_count, glm::mat4{1.0F});
  for (const std::uint32_t n : model_->nodeOrder) {
    const ModelNode& node = model_->nodes[n];
    world[n] = node.parent ? world[*node.parent] * node.rest.matrix() : node.rest.matrix();
  }
  for (cgltf_size n = 0; n < data_->nodes_count; ++n) {
    const cgltf_node& node = data_->nodes[n];
    if (node.mesh == nullptr) {
      continue;
    }
    if ((node.skin != nullptr) != model_->skin.has_value()) {
      return core::fail(
          std::format("node {}: a model with a skin may only have skinned meshes", n));
    }
    const glm::mat4 transform = model_->skin ? glm::mat4{1.0F} : world[n];
    for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
      const std::string owner = std::format("node {} primitive {}", n, p);
      auto primitive = readPrimitive(node.mesh->primitives[p], transform, owner);
      if (!primitive) {
        return std::unexpected{primitive.error()};
      }
      model_->primitives.push_back(std::move(*primitive));
    }
  }
  return {};
}

core::Result<ModelPrimitive> PrimitiveReader::readPrimitive(const cgltf_primitive& primitive,
                                                            const glm::mat4& transform,
                                                            const std::string& owner) {
  if (primitive.type != cgltf_primitive_type_triangles) {
    return core::fail(std::format("{}: only triangle lists are supported", owner));
  }
  const PrimitiveAttributes attributes = findAttributes(primitive);
  if (auto checked = checkAttributes(attributes, owner); !checked) {
    return std::unexpected{checked.error()};
  }
  const cgltf_size count = attributes.positions->count;
  ModelPrimitive out{.vertices = std::vector<ModelVertex>(count),
                     .indices = {},
                     .material = 0,
                     .hasNormals = attributes.normals != nullptr,
                     .hasUvs = attributes.uvs != nullptr,
                     .hasColors = attributes.colors != nullptr};
  if (auto result = readVertices(attributes, transform, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  if (auto result = readIndices(primitive, out, owner); !result) {
    return std::unexpected{result.error()};
  }
  indexCount_ += out.indices.size();
  if (auto result = checkTriangles(out, count, owner); !result) {
    return std::unexpected{result.error()};
  }
  out.material = primitive.material != nullptr ? indexIn(primitive.material, data_->materials)
                                               : defaultMaterial();
  return out;
}

core::Result<void> PrimitiveReader::checkAttributes(const PrimitiveAttributes& attributes,
                                                    const std::string& owner) {
  if (attributes.positions == nullptr || attributes.positions->type != cgltf_type_vec3) {
    return core::fail(std::format("{}: it has no POSITION", owner));
  }
  const cgltf_size count = attributes.positions->count;
  if (count > MaxModelVertices - vertexCount_) {
    return core::fail(
        std::format("{}: more than {} vertices in the model", owner, MaxModelVertices));
  }
  vertexCount_ += count;
  for (const cgltf_accessor* attribute : {attributes.normals, attributes.uvs, attributes.colors,
                                          attributes.joints, attributes.weights}) {
    if (attribute != nullptr && attribute->count != count) {
      return core::fail(std::format("{}: its attributes have different counts", owner));
    }
  }
  if (model_->skin && (attributes.joints == nullptr || attributes.weights == nullptr)) {
    return core::fail(std::format("{}: a skinned primitive needs JOINTS_0 and WEIGHTS_0", owner));
  }
  return {};
}

core::Result<void> PrimitiveReader::readVertices(const PrimitiveAttributes& attributes,
                                                 const glm::mat4& transform, ModelPrimitive& out,
                                                 const std::string& owner) const {
  if (auto result = readPositions(*attributes.positions, transform, out, owner); !result) {
    return result;
  }
  if (auto result = readNormals(attributes.normals, transform, out, owner); !result) {
    return result;
  }
  if (auto result = readUvs(attributes.uvs, out, owner); !result) {
    return result;
  }
  if (auto result = readColors(attributes.colors, out, owner); !result) {
    return result;
  }
  if (!model_->skin) {
    return {};
  }
  return readSkinning(*attributes.joints, *attributes.weights, model_->skin->joints.size(), out,
                      owner);
}

core::Result<void> PrimitiveReader::readIndices(const cgltf_primitive& primitive,
                                                ModelPrimitive& out,
                                                const std::string& owner) const {
  const cgltf_size count =
      primitive.indices != nullptr ? primitive.indices->count : out.vertices.size();
  if (primitive.indices != nullptr && primitive.indices->type != cgltf_type_scalar) {
    return core::fail(std::format("{}: the indices must be scalars", owner));
  }
  if (count > MaxModelIndices - indexCount_) {
    return core::fail(std::format("{}: more than {} indices in the model", owner, MaxModelIndices));
  }
  if (primitive.indices == nullptr) {
    out.indices.resize(count);
    for (cgltf_size v = 0; v < count; ++v) {
      out.indices[v] = static_cast<std::uint32_t>(v);
    }
    return {};
  }
  auto indices = readUints(primitive.indices, owner + " indices");
  if (!indices) {
    return std::unexpected{indices.error()};
  }
  out.indices = std::move(*indices);
  return {};
}

std::uint32_t PrimitiveReader::defaultMaterial() {
  if (!defaultMaterial_) {
    defaultMaterial_ = static_cast<std::uint32_t>(model_->materials.size());
    ModelMaterial material;
    material.name = "default";
    model_->materials.push_back(std::move(material));
  }
  return *defaultMaterial_;
}

} // namespace

core::Result<void> readModelMeshes(const cgltf_data& data, ModelData& model) {
  return PrimitiveReader{data, model}.readMeshes();
}

} // namespace dwe::assets
