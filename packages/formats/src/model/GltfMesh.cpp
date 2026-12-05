#include "GltfMesh.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <ranges>
#include <utility>

namespace dwe::formats::model::gltf {

namespace {

// A texture-modulating colour of 128 leaves the texel as it is.
constexpr double NeutralModulation = 128.0;
constexpr double FullColor = 255.0;

struct TextureMapping {
  int texture = -1;
  int palette = -1;
  std::array<std::array<float, 2>, 4> uvs{};
  // The kinds of the texels the UVs reach, when the palette knows them (TexturePalette::kinds).
  bool kindsKnown = false;
  bool hasPlain = false;
  bool hasStp = false;
};

// The texels a primitive reads, across VRAM in the primitive's depth, so a page and a texture can
// be compared.
struct TexelBox {
  std::uint8_t depth = 0;
  int texelsPerHalfword = 1;
  int pageX = 0;
  int pageY = 0;
  int minU = 0;
  int maxU = 0;
  int minV = 0;
  int maxV = 0;
};

TexelBox texelBoxOf(const TmdPrimitive& primitive) {
  const std::uint8_t depth = primitive.depth();
  const int texelsPerHalfword = 4 >> depth;
  const auto corners = std::span(primitive.uvs).first(primitive.vertexCount);
  const auto [minU, maxU] = std::ranges::minmax(corners | std::views::transform(&TmdUv::u));
  const auto [minV, maxV] = std::ranges::minmax(corners | std::views::transform(&TmdUv::v));
  return {.depth = depth,
          .texelsPerHalfword = texelsPerHalfword,
          .pageX = primitive.pageX() * texelsPerHalfword,
          .pageY = primitive.pageY(),
          .minU = minU,
          .maxU = maxU,
          .minV = minV,
          .maxV = maxV};
}

bool holds(const ModelTexture& texture, const TexelBox& box) {
  const int left = texture.pixelX * box.texelsPerHalfword;
  const int top = texture.pixelY;
  return texture.depth == box.depth && box.pageX + box.minU >= left &&
         box.pageX + box.maxU <= left + texture.width && box.pageY + box.minV >= top &&
         box.pageY + box.maxV <= top + texture.height;
}

// The palette of the texture the primitive reads: -1 when the texture has none, nothing when none
// of its palettes matches.
std::optional<int> paletteOf(const ModelTexture& texture, const TmdPrimitive& primitive,
                             std::uint8_t depth) {
  if (texture.palettes.empty()) {
    return -1;
  }
  const auto found = std::ranges::find_if(texture.palettes, [&](const TexturePalette& candidate) {
    return depth == TmdDirectColorDepth ||
           (candidate.clutX == primitive.clutX() && candidate.clutY == primitive.clutY());
  });
  if (found == texture.palettes.end()) {
    return std::nullopt;
  }
  return static_cast<int>(found - texture.palettes.begin());
}

// Finds which kinds of texel a box of the texture holds, in texels of the texture, both ends
// included (the far end is clipped to the texture, as UVs of a polygon's far edge may be one past).
void readKinds(TextureMapping& mapping, const ModelTexture& texture, const TexturePalette& palette,
               std::array<int, 2> from, std::array<int, 2> to) {
  const std::size_t width = texture.width;
  if (palette.kinds.size() != width * texture.height) {
    return;
  }
  mapping.kindsKnown = true;
  for (int y = from[1]; y <= std::min(to[1], texture.height - 1); ++y) {
    for (int x = from[0]; x <= std::min(to[0], texture.width - 1); ++x) {
      const TexelKind kind =
          palette.kinds[(static_cast<std::size_t>(y) * width) + static_cast<std::size_t>(x)];
      mapping.hasPlain = mapping.hasPlain || kind == TexelKind::Plain;
      mapping.hasStp = mapping.hasStp || kind == TexelKind::Stp;
    }
  }
}

TextureMapping mappingOn(const TmdPrimitive& primitive, const TexelBox& box,
                         const ModelTexture& texture, std::size_t index, int palette) {
  const int left = texture.pixelX * box.texelsPerHalfword;
  const int top = texture.pixelY;
  TextureMapping mapping{.texture = static_cast<int>(index),
                         .palette = palette,
                         .uvs = {},
                         .kindsKnown = false,
                         .hasPlain = false,
                         .hasStp = false};
  for (std::size_t c = 0; c < primitive.vertexCount; ++c) {
    const TmdUv& uv = primitive.uvs[c];
    mapping.uvs[c] = {
        static_cast<float>(box.pageX + uv.u - left) / static_cast<float>(texture.width),
        static_cast<float>(box.pageY + uv.v - top) / static_cast<float>(texture.height)};
  }
  if (palette >= 0) {
    readKinds(mapping, texture, texture.palettes[static_cast<std::size_t>(palette)],
              {box.pageX + box.minU - left, box.pageY + box.minV - top},
              {box.pageX + box.maxU - left, box.pageY + box.maxV - top});
  }
  return mapping;
}

// Finds the texture and palette a textured primitive reads, and its UVs on that texture.
core::Result<TextureMapping> mapTexture(const TmdPrimitive& primitive,
                                        std::span<const ModelTexture> textures) {
  if (primitive.depth() > TmdDirectColorDepth) {
    return core::fail(std::format("primitive has texture page {:#06x} with a reserved colour depth",
                                  primitive.tsb));
  }
  const TexelBox box = texelBoxOf(primitive);
  for (std::size_t i = 0; i < textures.size(); ++i) {
    if (!holds(textures[i], box)) {
      continue;
    }
    if (const auto palette = paletteOf(textures[i], primitive, box.depth)) {
      return mappingOn(primitive, box, textures[i], i, *palette);
    }
  }
  return core::fail(
      std::format("no texture holds texels u {}-{} v {}-{} of the {}-bit page at ({}, {}) with the "
                  "palette at ({}, {})",
                  box.minU, box.maxU, box.minV, box.maxV, 4 << box.depth, primitive.pageX(),
                  primitive.pageY(), primitive.clutX(), primitive.clutY()));
}

// A primitive placed in the bind pose, with the texels it reads.
struct PlacedPrimitive {
  const TmdPrimitive& primitive;
  const PlacedObject& placed;
  std::array<Vec3, 4> corners{};
  Vec3 face{};
  TextureMapping mapping;
};

void placeCorners(PlacedPrimitive& drawn) {
  const TmdPrimitive& primitive = drawn.primitive;
  auto& corners = drawn.corners;
  for (std::size_t i = 0; i < primitive.vertexCount; ++i) {
    corners[i] =
        drawn.placed.bind.apply(toGltf(drawn.placed.object.vertices[primitive.vertices[i]]));
  }
  const Vec3 edgeA{corners[1][0] - corners[0][0], corners[1][1] - corners[0][1],
                   corners[1][2] - corners[0][2]};
  const Vec3 edgeB{corners[2][0] - corners[0][0], corners[2][1] - corners[0][1],
                   corners[2][2] - corners[0][2]};
  // The faces are clockwise, so the outward face normal is B x A. It stands in for a normal of
  // length 0.
  drawn.face = normalized(cross(edgeB, edgeA), {0.0, 1.0, 0.0});
}

void appendFloats(std::vector<float>& to, const Vec3& values) {
  for (const double value : values) {
    to.push_back(static_cast<float>(value));
  }
}

void appendVertex(Group& group, const MaterialKey& material, const PlacedPrimitive& drawn,
                  std::size_t i) {
  const TmdPrimitive& primitive = drawn.primitive;
  appendFloats(group.positions, drawn.corners[i]);
  if (material.lit) {
    const std::size_t normal = primitive.normals[primitive.normalCount == 1 ? 0 : i];
    const Vec3 local = normalized(toGltf(drawn.placed.object.normals[normal]), {});
    appendFloats(group.normals,
                 local == Vec3{} ? drawn.face : rotate(drawn.placed.bind.rotation, local));
  }
  if (material.texture >= 0) {
    group.uvs.push_back(drawn.mapping.uvs[i][0]);
    group.uvs.push_back(drawn.mapping.uvs[i][1]);
  }
  if (material.hasColors()) {
    const TmdColor& color = primitive.colors[primitive.colorCount == 1 ? 0 : i];
    const double scale = material.textured ? NeutralModulation : FullColor;
    appendFloats(group.colors, {color.r / scale, color.g / scale, color.b / scale});
  }
  group.joints.insert(group.joints.end(), {static_cast<std::uint8_t>(drawn.placed.bone), 0, 0, 0});
  group.weights.insert(group.weights.end(), {1.0F, 0.0F, 0.0F, 0.0F});
}

void addTo(MaterialGroups& groups, const MaterialKey& material, const PlacedPrimitive& drawn) {
  Group& group = groups[material];
  const std::uint32_t first = group.vertexCount;
  for (std::size_t i = 0; i < drawn.primitive.vertexCount; ++i) {
    appendVertex(group, material, drawn, i);
  }
  group.vertexCount += drawn.primitive.vertexCount;
  group.indices.insert(group.indices.end(), {first, first + 2, first + 1});
  if (drawn.primitive.vertexCount == 4) {
    group.indices.insert(group.indices.end(), {first + 1, first + 2, first + 3});
  }
}

MaterialKey keyOf(const TmdPrimitive& primitive) {
  return {.textured = primitive.isTextured(),
          .texture = -1,
          .palette = -1,
          .part = ImagePart::All,
          .semiTransparent = primitive.isSemiTransparent(),
          .blending = 0,
          .doubleSided = primitive.isDoubleSided(),
          .lit = primitive.isLit()};
}

// A semi-transparent texture blends only its texels with STP; the console draws the others opaque.
void splitSemiTransparent(MaterialKey& key, const PlacedPrimitive& drawn,
                          std::span<const ModelTexture> textures, MaterialGroups& groups) {
  const TexturePalette& palette = textures[static_cast<std::size_t>(key.texture)]
                                      .palettes[static_cast<std::size_t>(key.palette)];
  MaterialKey opaque = key;
  opaque.semiTransparent = false;
  opaque.blending = 0;
  if (!drawn.mapping.hasStp) {
    key = opaque;
  } else if (drawn.mapping.hasPlain && !palette.plainPng.empty() && !palette.stpPng.empty()) {
    opaque.part = ImagePart::Plain;
    addTo(groups, opaque, drawn);
    key.part = ImagePart::Stp;
  }
}

} // namespace

core::Result<void> addPrimitive(const PlacedObject& placed, const TmdPrimitive& primitive,
                                std::span<const ModelTexture> textures, MaterialGroups& groups) {
  MaterialKey key = keyOf(primitive);
  PlacedPrimitive drawn{
      .primitive = primitive, .placed = placed, .corners = {}, .face = {}, .mapping = {}};
  if (key.textured) {
    key.blending = key.semiTransparent ? primitive.blending() : std::uint8_t{0};
    if (!textures.empty()) {
      auto mapped = mapTexture(primitive, textures);
      if (!mapped) {
        return std::unexpected(mapped.error());
      }
      drawn.mapping = *mapped;
      key.texture = drawn.mapping.texture;
      key.palette = drawn.mapping.palette;
    }
  }
  placeCorners(drawn);
  if (key.semiTransparent && drawn.mapping.kindsKnown) {
    splitSemiTransparent(key, drawn, textures, groups);
  }
  addTo(groups, key, drawn);
  return {};
}

} // namespace dwe::formats::model::gltf
