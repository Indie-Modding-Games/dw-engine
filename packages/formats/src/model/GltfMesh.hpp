#pragma once

#include <CoreError.hpp>
#include <ModelGltf.hpp>
#include <ModelTmd.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "GltfMath.hpp"

namespace dwe::formats::model::gltf {

// Which texels of its image a material draws (TexturePalette: plainPng, stpPng).
enum class ImagePart : std::uint8_t { All, Plain, Stp };

// What makes two primitives need different glTF materials.
struct MaterialKey {
  bool textured = false;
  int texture = -1; // -1: no texture given
  int palette = -1; // -1: no image
  ImagePart part = ImagePart::All;
  bool semiTransparent = false;
  std::uint8_t blending = 0; // the TSB's semi-transparency mode, for textured primitives
  bool doubleSided = false;
  bool lit = true;

  auto operator<=>(const MaterialKey&) const = default;

  [[nodiscard]] bool hasColors() const { return !textured || !lit; }
};

// The vertices of the primitives that share a material.
struct Group {
  std::vector<float> positions;
  std::vector<float> normals;
  std::vector<float> uvs;
  std::vector<float> colors;
  std::vector<std::uint8_t> joints;
  std::vector<float> weights;
  std::vector<std::uint32_t> indices;
  std::uint32_t vertexCount = 0;
};

using MaterialGroups = std::map<MaterialKey, Group>;

// Where a primitive of a bone's object is drawn.
struct PlacedObject {
  const TmdObject& object;
  const Rigid& bind;
  std::size_t bone = 0;
};

// Adds a primitive's corners to its group. The console draws clockwise faces as the front, glTF
// counter-clockwise ones, so the triangles are written in reverse order; a quad is the triangles
// (0, 1, 2) and (1, 3, 2).
core::Result<void> addPrimitive(const PlacedObject& placed, const TmdPrimitive& primitive,
                                std::span<const ModelTexture> textures, MaterialGroups& groups);

} // namespace dwe::formats::model::gltf
