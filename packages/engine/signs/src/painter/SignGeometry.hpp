#pragma once

#include <dwe/signs/sign_overlay.hpp>

#include <array>
#include <optional>
#include <utility>

// Where a sign's text box lands in the image, and the maps between the box and the image.
namespace dwe::signs::painter {

// A projective map of the plane, row-major 3x3.
using Matrix = std::array<double, 9>;

using Quad = std::array<PixelPoint, 4>;

// Whether a point is inside a quadrilateral (any winding; crossing count).
bool insideQuad(const Quad& quad, float x, float y);

std::optional<Matrix> invert(const Matrix& m);

// The map of the unit square's corners (0,0), (1,0), (1,1), (0,1) onto a quadrilateral
// (Heckbert's square-to-quad).
Matrix squareToQuad(const Quad& quad);

// A point of the image in the unit square by the image-to-box map; none where the map has no
// finite value.
std::optional<PixelPoint> mapPoint(const Matrix& m, double x, double y);

// Where the text box's corners land in the image, and the box's size.
std::pair<Quad, PixelPoint> placeBox(const Sign& sign);

} // namespace dwe::signs::painter
