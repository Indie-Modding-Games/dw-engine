#pragma once

#include <UiMinimap.hpp>
#include <UiMinimapGround.hpp>

#include <RmlUi/Core/Decorator.h>

#include <vector>

#include "DiscMesh.hpp"

namespace dwe::ui {

class MinimapPaintings;

// The RCSS names of the round minimap (an engine improvement; the original has none). Both fill the
// element's box with a disc of the current map (MinimapDiscState) on a colour of its own, so the
// element's box is exactly the map's disc and the markers inside it are placed in percent of it.
// `minimap-ground(<back> <floor> <edge> <exit> <picture> <around> <dim> <gain>)` is the disc alone,
// painted as the skin says (MinimapGroundStyle); its ring is made of `disc-band` and `day-arc`.
// `minimap-disc(<ring-style> <fill> <ring-color> <glow-color> <ring-width> <glow-width>)` paints
// the ground in the engine's glassy blue and draws a ring and its glow outside the disc: ring-style
// `plain` is one ring with a soft glow outside and a faint shade inside; `original` is four stripes
// of ring-width each in the original box's border colours (ui.c: renderUIBoxBorder), black, light
// cyan, dark cyan and black from the inside out.
inline constexpr const char* MinimapDiscDecorator = "minimap-disc";
inline constexpr const char* MinimapGroundDecorator = "minimap-ground";

// What the round minimap shows now: written by the UI when the map changes and every frame the
// player moves, read by every decorator of it when it draws.
struct MinimapDiscState {
  MinimapPaintings* paintings = nullptr;
  MinimapDiscView view;
};

enum class MinimapRingStyle : unsigned char { Plain, Original };

// The bands of minimap-disc's ring in pixels: `ring` and `glow` are straight 0xRRGGBBAA colours.
[[nodiscard]] std::vector<DiscBand> minimapRingBands(MinimapRingStyle style, unsigned ring,
                                                     unsigned glow, float ringWidth,
                                                     float glowWidth);

class MinimapDiscInstancer final : public Rml::DecoratorInstancer {
public:
  // The state must outlive the instancer and every decorator it makes.
  explicit MinimapDiscInstancer(const MinimapDiscState& state);

  Rml::SharedPtr<Rml::Decorator>
  InstanceDecorator(const Rml::String& name, const Rml::PropertyDictionary& properties,
                    const Rml::DecoratorInstancerInterface& instancer) override;

private:
  const MinimapDiscState* state_;
  Rml::PropertyId ringStyle_;
  Rml::PropertyId fill_;
  Rml::PropertyId ringColour_;
  Rml::PropertyId glowColour_;
  Rml::PropertyId ringWidth_;
  Rml::PropertyId glowWidth_;
};

class MinimapGroundInstancer final : public Rml::DecoratorInstancer {
public:
  explicit MinimapGroundInstancer(const MinimapDiscState& state);

  Rml::SharedPtr<Rml::Decorator>
  InstanceDecorator(const Rml::String& name, const Rml::PropertyDictionary& properties,
                    const Rml::DecoratorInstancerInterface& instancer) override;

private:
  const MinimapDiscState* state_;
  Rml::PropertyId back_;
  Rml::PropertyId floor_;
  Rml::PropertyId edge_;
  Rml::PropertyId exit_;
  Rml::PropertyId picture_;
  Rml::PropertyId around_;
  Rml::PropertyId dim_;
  Rml::PropertyId gain_;
};

} // namespace dwe::ui
