#pragma once

#include <dwe/signs/sign_font.hpp>

#include <cstdint>

// The effects drawn from the letters' coverage: an outline grows it, a glow blurs it.
namespace dwe::signs::painter {

// Grows coverage by `radius` pixels (alternating square and cross steps: an octagon).
Coverage dilate(const Coverage& source, std::int32_t radius);

// Three box blurs of `radius` along each axis: close to a Gaussian.
Coverage blur(const Coverage& source, std::int32_t radius);

// The coverage at a point between pixels, interpolated from the four nearest.
float sample(const Coverage& coverage, float x, float y);

} // namespace dwe::signs::painter
