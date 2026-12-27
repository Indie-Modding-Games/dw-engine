#pragma once

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Mesh.h>

#include <optional>

namespace dwe::ui {

// The round shapes of the minimap and the pieces round it. Colours are straight 0xRRGGBBAA, angles
// go clockwise from the top in degrees.

[[nodiscard]] Rml::ColourbPremultiplied premultiplied(unsigned rgba, float opacity);
[[nodiscard]] unsigned rgbaOf(const Rml::Colourb& colour);
[[nodiscard]] unsigned withAlpha(unsigned rgba, unsigned alpha);

// One band round a disc, from `inner` to `outer` pixels out of its rim (negative is inside it),
// with a colour at each edge that fades between them.
struct DiscBand {
  float inner = 0.0F;
  float outer = 0.0F;
  unsigned innerColour = 0;
  unsigned outerColour = 0;
};

struct Disc {
  Rml::Vector2f centre;
  float radius = 0.0F;
};

// The disc that fills an element's box; none for a box with no size or that is not
// drawn.
[[nodiscard]] std::optional<Disc> discIn(Rml::Element& element, Rml::BoxArea area);

// A filled disc.
void addDisc(Rml::Mesh& mesh, const Disc& disc, unsigned colour, float opacity);

// A disc of a picture: its middle and how far the rim is from it, in texture coordinates.
struct DiscWindow {
  Rml::Vector2f centre{0.5F, 0.5F};
  Rml::Vector2f radius{0.5F, 0.5F};

  bool operator==(const DiscWindow&) const = default;
};
[[nodiscard]] Rml::Mesh discOfPicture(const Disc& disc, const DiscWindow& window, float opacity);

// A band with soft edges, one pixel wide.
void addBand(Rml::Mesh& mesh, const Disc& disc, const DiscBand& band, float opacity);

// A part of a band: from one angle to another, with a colour at each end.
struct ArcPiece {
  float from = 0.0F;
  float to = 0.0F;
  unsigned fromColour = 0;
  unsigned toColour = 0;
};
void addArc(Rml::Mesh& mesh, const Disc& disc, float inner, float outer, const ArcPiece& piece,
            float opacity);

} // namespace dwe::ui
