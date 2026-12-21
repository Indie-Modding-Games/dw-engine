#pragma once

#include <UiHostTables.hpp>

#include <array>
#include <cstdint>

namespace dwe::ui {

// The draw flags of dwe_ui_draw.
// The draw is clipped to its scissor; without it, to the whole target.
inline constexpr std::uint32_t UiDrawScissor = DWE_UI_DRAW_SCISSOR;
// The texture is the disc's pixel art, drawn with sharp texel edges at any size (rml.slang).
inline constexpr std::uint32_t UiDrawSharp = DWE_UI_DRAW_SHARP;
// The draw carries a column-major 4x4 transform in xform4 instead of its affine one.
inline constexpr std::uint32_t UiDrawXform4 = DWE_UI_DRAW_XFORM4;

// One draw of the frame (dwe_ui_draw): indexed triangles of one host geometry moved by translate,
// under a 2D affine transform (a b c d e f) or a 4x4 one, with a texture (0: plain colour), inside
// a scissor (x y w h in pixels from the top left).
using UiDrawItem = dwe_ui_draw;

inline constexpr std::array<float, 6> IdentityAffine{1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F};

// The frame's draws in order (dwe_ui_draw_list), owned by the backend and valid until its next
// update.
using UiDrawList = dwe_ui_draw_list;

} // namespace dwe::ui
