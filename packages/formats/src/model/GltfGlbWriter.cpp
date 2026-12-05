#include <cgltf_write.h>

#include <deque>
#include <format>
#include <iterator>

#include "GltfDocument.hpp"

namespace dwe::formats::model::gltf {

namespace {

constexpr std::uint32_t GlbMagic = 0x46546C67; // "glTF"
constexpr std::uint32_t GlbVersion = 2;
constexpr std::uint32_t GlbJsonChunk = 0x4E4F534A; // "JSON"
constexpr std::uint32_t GlbBinChunk = 0x004E4942;  // "BIN\0"

// cgltf's structures point at each other, so each part lives here until the JSON is written.
struct LinkedBuffers {
  std::deque<std::string> strings;
  cgltf_buffer buffer{};
  std::vector<cgltf_buffer_view> views;
  std::vector<cgltf_accessor> accessors;

  char* text(std::string value) { return strings.emplace_back(std::move(value)).data(); }
};

struct LinkedMesh {
  std::vector<cgltf_image> images;
  std::vector<cgltf_texture> textures;
  cgltf_sampler sampler{.name = nullptr,
                        .mag_filter = cgltf_filter_type_nearest,
                        .min_filter = cgltf_filter_type_nearest,
                        .wrap_s = cgltf_wrap_mode_clamp_to_edge,
                        .wrap_t = cgltf_wrap_mode_clamp_to_edge,
                        .extras = {},
                        .extensions_count = 0,
                        .extensions = nullptr};
  std::vector<cgltf_material> materials;
  std::vector<std::vector<cgltf_attribute>> attributes;
  std::vector<cgltf_primitive> primitives;
  cgltf_mesh mesh{};
};

struct LinkedScene {
  std::vector<cgltf_node> nodes;
  std::vector<std::vector<cgltf_node*>> children;
  std::vector<cgltf_node*> joints;
  std::vector<cgltf_node*> roots;
  cgltf_skin skin{};
  cgltf_scene scene{};
};

struct LinkedAnimations {
  std::vector<std::vector<cgltf_animation_sampler>> samplers;
  std::vector<std::vector<cgltf_animation_channel>> channels;
  std::vector<cgltf_animation> animations;
};

struct Linked {
  LinkedBuffers buffers;
  LinkedMesh mesh;
  LinkedScene scene;
  LinkedAnimations animations;
};

template <typename T>
void copyFloats(const T& from, std::span<float> to) {
  for (std::size_t i = 0; i < from.size(); ++i) {
    to[i] = static_cast<float>(from[i]);
  }
}

void linkBuffers(LinkedBuffers& linked, const Document& document) {
  linked.buffer.size = document.bin.size();
  linked.views.resize(document.views.size());
  for (std::size_t i = 0; i < linked.views.size(); ++i) {
    linked.views[i].buffer = &linked.buffer;
    linked.views[i].offset = document.views[i].first;
    linked.views[i].size = document.views[i].second;
  }
  linked.accessors.resize(document.accessors.size());
  for (std::size_t i = 0; i < linked.accessors.size(); ++i) {
    const AccessorInfo& info = document.accessors[i];
    cgltf_accessor& accessor = linked.accessors[i];
    accessor.buffer_view = &linked.views[info.view];
    accessor.component_type = info.component;
    accessor.type = info.type;
    accessor.count = info.count;
    accessor.has_min = info.withBounds ? 1 : 0;
    accessor.has_max = info.withBounds ? 1 : 0;
    std::ranges::copy(info.min, std::begin(accessor.min));
    std::ranges::copy(info.max, std::begin(accessor.max));
  }
}

void linkImages(LinkedMesh& mesh, LinkedBuffers& buffers, const Document& document) {
  mesh.images.resize(document.imageViews.size());
  mesh.textures.resize(mesh.images.size());
  for (std::size_t i = 0; i < mesh.images.size(); ++i) {
    mesh.images[i].buffer_view = &buffers.views[document.imageViews[i]];
    mesh.images[i].mime_type = buffers.text("image/png");
    mesh.textures[i].image = &mesh.images[i];
    mesh.textures[i].sampler = &mesh.sampler;
  }
}

void linkMaterials(LinkedMesh& mesh, LinkedBuffers& buffers, const Document& document) {
  mesh.materials.resize(document.materials.size());
  for (std::size_t i = 0; i < mesh.materials.size(); ++i) {
    const MaterialKey& key = document.materials[i];
    cgltf_material& material = mesh.materials[i];
    material.name = buffers.text(std::format("material_{:02}", i));
    material.has_pbr_metallic_roughness = 1;
    std::ranges::fill(material.pbr_metallic_roughness.base_color_factor, 1.0F);
    material.pbr_metallic_roughness.metallic_factor = 0.0F;
    material.pbr_metallic_roughness.roughness_factor = 1.0F;
    if (const auto image = document.materialImages[i]) {
      material.pbr_metallic_roughness.base_color_texture.texture = &mesh.textures[*image];
      material.pbr_metallic_roughness.base_color_texture.scale = 1.0F;
    }
    // Texel 0 of a palette is transparent on the console; a semi-transparent primitive blends.
    material.alpha_mode = cgltf_alpha_mode_opaque;
    if (key.semiTransparent) {
      material.alpha_mode = cgltf_alpha_mode_blend;
    } else if (key.textured) {
      material.alpha_mode = cgltf_alpha_mode_mask;
    }
    material.alpha_cutoff = 0.5F;
    material.double_sided = key.doubleSided ? 1 : 0;
    material.unlit = key.lit ? 0 : 1;
    material.extras.data = buffers.text(document.materialExtras[i]);
  }
}

void linkPrimitives(LinkedMesh& mesh, LinkedBuffers& buffers, const Document& document) {
  mesh.attributes.resize(document.primitives.size());
  mesh.primitives.resize(document.primitives.size());
  for (std::size_t i = 0; i < mesh.primitives.size(); ++i) {
    const PrimitiveInfo& info = document.primitives[i];
    for (const AttributeInfo& attribute : info.attributes) {
      cgltf_attribute& linked = mesh.attributes[i].emplace_back();
      linked.name = buffers.text(attribute.name);
      linked.type = attribute.type;
      linked.data = &buffers.accessors[attribute.accessor];
    }
    mesh.primitives[i].type = cgltf_primitive_type_triangles;
    mesh.primitives[i].indices = &buffers.accessors[info.indices];
    mesh.primitives[i].material = &mesh.materials[info.material];
    mesh.primitives[i].attributes = mesh.attributes[i].data();
    mesh.primitives[i].attributes_count = mesh.attributes[i].size();
  }
  mesh.mesh.name = buffers.text("model");
  mesh.mesh.primitives = mesh.primitives.data();
  mesh.mesh.primitives_count = mesh.primitives.size();
}

// The bones, then the node of the skinned mesh. glTF ignores a skinned mesh node's transform, so it
// sits at the root of the scene.
void linkNodes(LinkedScene& scene, LinkedBuffers& buffers, const Document& document) {
  scene.nodes.resize(document.nodes.size() + 1);
  scene.children.resize(scene.nodes.size());
  for (std::size_t i = 0; i < document.nodes.size(); ++i) {
    const NodeInfo& info = document.nodes[i];
    cgltf_node& node = scene.nodes[i];
    node.name = buffers.text(info.name);
    for (const std::size_t child : info.children) {
      scene.children[i].push_back(&scene.nodes[child]);
      scene.nodes[child].parent = &node;
    }
    node.children = scene.children[i].data();
    node.children_count = scene.children[i].size();
    node.has_translation = 1;
    node.has_rotation = 1;
    node.has_scale = 1;
    copyFloats(info.translation, std::span<float>(node.translation));
    copyFloats(info.rotation, std::span<float>(node.rotation));
    copyFloats(info.scale, std::span<float>(node.scale));
  }
}

void linkSkin(Linked& linked, const Document& document, std::size_t boneCount) {
  LinkedScene& scene = linked.scene;
  for (std::size_t i = 0; i < boneCount; ++i) {
    scene.joints.push_back(&scene.nodes[i]);
    if (scene.nodes[i].parent == nullptr) {
      scene.roots.push_back(&scene.nodes[i]);
    }
  }
  scene.skin.joints = scene.joints.data();
  scene.skin.joints_count = scene.joints.size();
  scene.skin.skeleton = scene.roots.size() == 1 ? scene.roots.front() : nullptr;
  scene.skin.inverse_bind_matrices = &linked.buffers.accessors[document.inverseBindMatrices];

  cgltf_node& meshNode = scene.nodes.back();
  meshNode.name = linked.buffers.text("model");
  meshNode.mesh = &linked.mesh.mesh;
  meshNode.skin = &scene.skin;
  scene.roots.push_back(&meshNode);
  scene.scene.nodes = scene.roots.data();
  scene.scene.nodes_count = scene.roots.size();
}

void linkAnimation(Linked& linked, const AnimationInfo& info, std::size_t i) {
  LinkedAnimations& animations = linked.animations;
  auto& samplers = animations.samplers[i];
  auto& channels = animations.channels[i];
  samplers.resize(info.channels.size());
  channels.resize(info.channels.size());
  for (std::size_t c = 0; c < info.channels.size(); ++c) {
    samplers[c].input = &linked.buffers.accessors[info.channels[c].input];
    samplers[c].output = &linked.buffers.accessors[info.channels[c].output];
    samplers[c].interpolation = cgltf_interpolation_type_linear;
    channels[c].sampler = &samplers[c];
    channels[c].target_node = &linked.scene.nodes[info.channels[c].node];
    channels[c].target_path = info.channels[c].path;
  }
  cgltf_animation& animation = animations.animations[i];
  animation.name = linked.buffers.text(info.name);
  animation.samplers = samplers.data();
  animation.samplers_count = samplers.size();
  animation.channels = channels.data();
  animation.channels_count = channels.size();
  animation.extras.data = linked.buffers.text(info.extras);
}

void linkAnimations(Linked& linked, const Document& document) {
  const std::size_t count = document.animations.size();
  linked.animations.samplers.resize(count);
  linked.animations.channels.resize(count);
  linked.animations.animations.resize(count);
  for (std::size_t i = 0; i < count; ++i) {
    linkAnimation(linked, document.animations[i], i);
  }
}

void assembleBuffers(cgltf_data& data, Linked& linked) {
  LinkedBuffers& buffers = linked.buffers;
  data.asset.version = buffers.text("2.0");
  data.asset.generator = buffers.text("dwx");
  data.asset.extras.data = buffers.text(
      R"({"axes":"console Y down turned 180 degrees about X","units":"original model units"})");
  data.buffers = &buffers.buffer;
  data.buffers_count = 1;
  data.buffer_views = buffers.views.data();
  data.buffer_views_count = buffers.views.size();
  data.accessors = buffers.accessors.data();
  data.accessors_count = buffers.accessors.size();
}

void assembleMesh(cgltf_data& data, LinkedMesh& mesh) {
  data.images = mesh.images.data();
  data.images_count = mesh.images.size();
  data.samplers = mesh.images.empty() ? nullptr : &mesh.sampler;
  data.samplers_count = mesh.images.empty() ? 0 : 1;
  data.textures = mesh.textures.data();
  data.textures_count = mesh.textures.size();
  data.materials = mesh.materials.data();
  data.materials_count = mesh.materials.size();
  data.meshes = &mesh.mesh;
  data.meshes_count = 1;
}

void assembleScene(cgltf_data& data, LinkedScene& scene, LinkedAnimations& animations) {
  data.skins = &scene.skin;
  data.skins_count = 1;
  data.nodes = scene.nodes.data();
  data.nodes_count = scene.nodes.size();
  data.scenes = &scene.scene;
  data.scenes_count = 1;
  data.scene = &scene.scene;
  data.animations = animations.animations.data();
  data.animations_count = animations.animations.size();
}

core::Result<std::string> writeJson(const cgltf_data& data) {
  const cgltf_options options{};
  const cgltf_size jsonSize = cgltf_write(&options, nullptr, 0, &data);
  std::string json(jsonSize, '\0');
  if (jsonSize == 0 || cgltf_write(&options, json.data(), jsonSize, &data) != jsonSize) {
    return core::fail("could not write the glTF document");
  }
  json.resize(jsonSize - 1); // without the terminating NUL
  while (json.size() % GlbAlignment != 0) {
    json.push_back(' ');
  }
  return json;
}

core::Result<std::vector<std::byte>> wrapGlb(const std::string& json, std::vector<std::byte> bin) {
  while (bin.size() % GlbAlignment != 0) {
    bin.push_back(std::byte{0});
  }
  const std::size_t total = 12 + 8 + json.size() + 8 + bin.size();
  if (total > std::numeric_limits<std::uint32_t>::max()) {
    return core::fail(std::format("the model takes {} bytes, more than a GLB can hold", total));
  }
  std::vector<std::byte> glb;
  glb.reserve(total);
  const auto u32 = [&](std::size_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
      glb.push_back(static_cast<std::byte>((value >> shift) & 0xFFU));
    }
  };
  u32(GlbMagic);
  u32(GlbVersion);
  u32(total);
  u32(json.size());
  u32(GlbJsonChunk);
  std::ranges::transform(json, std::back_inserter(glb),
                         [](char c) { return static_cast<std::byte>(c); });
  u32(bin.size());
  u32(GlbBinChunk);
  glb.insert(glb.end(), bin.begin(), bin.end());
  return glb;
}

} // namespace

core::Result<std::vector<std::byte>> writeGlb(Document& document, std::size_t boneCount) {
  Linked linked;
  linkBuffers(linked.buffers, document);
  linkImages(linked.mesh, linked.buffers, document);
  linkMaterials(linked.mesh, linked.buffers, document);
  linkPrimitives(linked.mesh, linked.buffers, document);
  linkNodes(linked.scene, linked.buffers, document);
  linkSkin(linked, document, boneCount);
  linkAnimations(linked, document);

  cgltf_data data{};
  assembleBuffers(data, linked);
  assembleMesh(data, linked.mesh);
  assembleScene(data, linked.scene, linked.animations);
  const auto json = writeJson(data);
  if (!json) {
    return std::unexpected(json.error());
  }
  return wrapGlb(*json, std::move(document.bin));
}

} // namespace dwe::formats::model::gltf
