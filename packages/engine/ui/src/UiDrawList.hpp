#pragma once

#include <UiHostTables.hpp>

#include <array>
#include <cstdint>

namespace dwe::ui {

enum : std::uint32_t {
  // The draw is clipped to its scissor; without it, to the whole target.
  UiDrawScissor = 1U << 0U,
  // The texture is the disc's pixel art, drawn with sharp texel edges at any size (rml.slang).
  UiDrawSharp = 1U << 1U,
  // The draw carries a column-major 4x4 transform in xform4 instead of its affine one.
  UiDrawXform4 = 1U << 2U,
};

// One draw of the frame, shaped like dwe_ui_draw: indexed triangles of one host geometry moved by
// translate, under a 2D affine transform (a b c d e f) or a 4x4 one, with a texture (0: plain
// colour), inside a scissor (x y w h in pixels from the top left).
struct UiDrawItem {
  HostGeometry geom;
  HostTexture tex;
  std::array<float, 2> translate;
  std::array<float, 6> affine;
  std::array<std::int32_t, 4> scissor;
  std::uint32_t flags;
  const float* xform4;
};

inline constexpr std::array<float, 6> IdentityAffine{1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F};

// The frame's draws in order, owned by the backend and valid until its next update.
struct UiDrawList {
  std::uint32_t size;
  std::uint32_t count;
  const UiDrawItem* draws;
};

} // namespace dwe::ui
