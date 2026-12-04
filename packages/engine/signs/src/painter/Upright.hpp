#pragma once

#include <dwe/signs/sign_font.hpp>
#include <dwe/signs/sign_painter.hpp>

// The sign's text drawn upright, before it is mapped onto the image.
namespace dwe::signs::painter {

// The upright text, Supersample times larger than the box, with room around it for the effects:
// box point (u, v) is coverage point ((u + pad) * Supersample, (v + pad) * Supersample).
struct Upright {
  Coverage fill;
  Coverage outline;
  Coverage glow;
  float pad = 0.0F;
};

Upright drawUpright(const Sign& sign, const SignTextLayout& layout, const SignFont& font);

} // namespace dwe::signs::painter
