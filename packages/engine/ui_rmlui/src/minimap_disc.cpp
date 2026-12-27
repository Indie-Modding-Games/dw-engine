#include "minimap_disc.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/PropertyDictionary.h>
#include <RmlUi/Core/RenderManager.h>
#include <RmlUi/Core/Texture.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "markers/MinimapPaintings.hpp"

namespace dwe::ui {
namespace {

// The original box's border colours (original_box.cpp), as straight 0xRRGGBBAA.
constexpr unsigned OriginalBlack = 0x020202FFU;
constexpr unsigned OriginalLight = 0x90D9FAFFU;
constexpr unsigned OriginalDark = 0x4A9FC5FFU;

// How far the plain ring's shade reaches inside the map, in ring widths, and how strong it is.
constexpr float ShadeWidths = 2.5F;
constexpr unsigned ShadeAlpha = 0x70U;

struct Ring {
  MinimapRingStyle style = MinimapRingStyle::Plain;
  unsigned colour = 0;
  unsigned glow = 0;
  Rml::NumericValue width;
  Rml::NumericValue glowWidth;
};

struct Params {
  unsigned fill = 0;
  MinimapGroundStyle ground;
  std::optional<Ring> ring;
};

struct DiscElementData {
  Rml::Geometry fill;
  Rml::Geometry ring;
  Disc disc;
  // The map's disc, made again when the view, the painting or the opacity changes.
  Rml::Geometry map;
  std::string source;
  Rml::Texture texture;
  DiscWindow window;
  float opacity = -1.0F;
};

class MinimapDisc final : public Rml::Decorator {
public:
  MinimapDisc(const MinimapDiscState& state, Params params)
      : state_{&state}, params_{std::move(params)} {}

  Rml::DecoratorDataHandle GenerateElementData(Rml::Element* element,
                                               Rml::BoxArea paintArea) const override {
    Rml::RenderManager* render = element->GetRenderManager();
    const std::optional<Disc> disc = discIn(*element, paintArea);
    if (!disc) {
      return Rml::Decorator::INVALID_DECORATORDATAHANDLE;
    }
    const float opacity = element->GetComputedValues().opacity();
    Rml::Mesh fill;
    addDisc(fill, *disc, params_.fill, opacity);
    Rml::Mesh ring;
    if (params_.ring) {
      const Ring& made = *params_.ring;
      for (const DiscBand& band :
           minimapRingBands(made.style, made.colour, made.glow,
                            std::max(1.0F, std::round(element->ResolveLength(made.width))),
                            std::max(0.0F, element->ResolveLength(made.glowWidth)))) {
        addBand(ring, *disc, band, opacity);
      }
    }
    auto* data = new DiscElementData{};
    data->fill = render->MakeGeometry(std::move(fill));
    data->ring = render->MakeGeometry(std::move(ring));
    data->disc = *disc;
    return reinterpret_cast<Rml::DecoratorDataHandle>(data);
  }

  void ReleaseElementData(Rml::DecoratorDataHandle handle) const override {
    delete reinterpret_cast<DiscElementData*>(handle);
  }

  void RenderElement(Rml::Element* element, Rml::DecoratorDataHandle handle) const override {
    auto* data = reinterpret_cast<DiscElementData*>(handle);
    const Rml::Vector2f offset = element->GetAbsoluteOffset(Rml::BoxArea::Border);
    data->fill.Render(offset);
    renderMap(*element, *data, offset);
    if (params_.ring) {
      data->ring.Render(offset);
    }
  }

private:
  void renderMap(Rml::Element& element, DiscElementData& data, Rml::Vector2f offset) const {
    Rml::RenderManager* render = element.GetRenderManager();
    const std::string& source = state_->paintings->source(params_.ground, data.disc.radius);
    if (render == nullptr || source.empty()) {
      return;
    }
    if (data.source != source) {
      data.source = source;
      data.texture = render->LoadTexture(data.source);
      data.opacity = -1.0F;
    }
    const float opacity = element.GetComputedValues().opacity();
    const DiscWindow window{.centre = {state_->view.centre.u, state_->view.centre.v},
                            .radius = {state_->view.radiusU, state_->view.radiusV}};
    if (opacity != data.opacity || window != data.window) {
      data.opacity = opacity;
      data.window = window;
      data.map = render->MakeGeometry(discOfPicture(data.disc, window, opacity));
    }
    data.map.Render(offset, data.texture);
  }

  const MinimapDiscState* state_;
  Params params_;
};

} // namespace

std::vector<DiscBand> minimapRingBands(MinimapRingStyle style, unsigned ring, unsigned glow,
                                       float ringWidth, float glowWidth) {
  std::vector<DiscBand> bands;
  if (style == MinimapRingStyle::Original) {
    // From the inside out, as the original box's left edge from its inside: black, light, dark,
    // black.
    float at = 0.0F;
    for (const unsigned colour : {OriginalBlack, OriginalLight, OriginalDark, OriginalBlack}) {
      bands.push_back(
          {.inner = at, .outer = at + ringWidth, .innerColour = colour, .outerColour = colour});
      at += ringWidth;
    }
    if (glowWidth > 0.0F) {
      bands.push_back({.inner = at,
                       .outer = at + glowWidth,
                       .innerColour = glow,
                       .outerColour = withAlpha(glow, 0)});
    }
    return bands;
  }
  bands.push_back({.inner = -ShadeWidths * ringWidth,
                   .outer = 0.0F,
                   .innerColour = withAlpha(ring, 0),
                   .outerColour = withAlpha(ring, std::min(ShadeAlpha, ring & 0xFFU))});
  bands.push_back({.inner = 0.0F, .outer = ringWidth, .innerColour = ring, .outerColour = ring});
  if (glowWidth > 0.0F) {
    bands.push_back({.inner = ringWidth,
                     .outer = ringWidth + glowWidth,
                     .innerColour = glow,
                     .outerColour = withAlpha(glow, 0)});
  }
  return bands;
}

MinimapDiscInstancer::MinimapDiscInstancer(const MinimapDiscState& state) : state_{&state} {
  ringStyle_ =
      RegisterProperty("ring-style", "plain").AddParser("keyword", "plain, original").GetId();
  fill_ = RegisterProperty("fill", "#0d121ad0").AddParser("color").GetId();
  ringColour_ = RegisterProperty("ring-color", "#8fd8ff").AddParser("color").GetId();
  glowColour_ = RegisterProperty("glow-color", "#3aa8ff80").AddParser("color").GetId();
  ringWidth_ = RegisterProperty("ring-width", "3dp").AddParser("length").GetId();
  glowWidth_ = RegisterProperty("glow-width", "8dp").AddParser("length").GetId();
  RegisterShorthand("decorator", "ring-style, fill, ring-color, glow-color, ring-width, glow-width",
                    Rml::ShorthandType::FallThrough);
}

Rml::SharedPtr<Rml::Decorator>
MinimapDiscInstancer::InstanceDecorator(const Rml::String& /*name*/,
                                        const Rml::PropertyDictionary& properties,
                                        const Rml::DecoratorInstancerInterface& /*instancer*/) {
  const Rml::Property* style = properties.GetProperty(ringStyle_);
  const Rml::Property* fill = properties.GetProperty(fill_);
  const Rml::Property* ring = properties.GetProperty(ringColour_);
  const Rml::Property* glow = properties.GetProperty(glowColour_);
  const Rml::Property* ringWidth = properties.GetProperty(ringWidth_);
  const Rml::Property* glowWidth = properties.GetProperty(glowWidth_);
  if (style == nullptr || fill == nullptr || ring == nullptr || glow == nullptr ||
      ringWidth == nullptr || glowWidth == nullptr) {
    return nullptr;
  }
  return Rml::MakeShared<MinimapDisc>(
      *state_, Params{.fill = rgbaOf(fill->Get<Rml::Colourb>()),
                      .ground = {},
                      .ring = Ring{.style = style->Get<int>() == 1 ? MinimapRingStyle::Original
                                                                   : MinimapRingStyle::Plain,
                                   .colour = rgbaOf(ring->Get<Rml::Colourb>()),
                                   .glow = rgbaOf(glow->Get<Rml::Colourb>()),
                                   .width = ringWidth->GetNumericValue(),
                                   .glowWidth = glowWidth->GetNumericValue()}});
}

MinimapGroundInstancer::MinimapGroundInstancer(const MinimapDiscState& state) : state_{&state} {
  back_ = RegisterProperty("back", "#0d121ad0").AddParser("color").GetId();
  floor_ = RegisterProperty("floor", "#86bce2").AddParser("color").GetId();
  edge_ = RegisterProperty("edge", "#e8f6ff").AddParser("color").GetId();
  exit_ = RegisterProperty("exit", "#ffb547").AddParser("color").GetId();
  picture_ = RegisterProperty("picture", "0").AddParser("number").GetId();
  around_ = RegisterProperty("around", "0").AddParser("number").GetId();
  dim_ = RegisterProperty("dim", "0.4").AddParser("number").GetId();
  gain_ = RegisterProperty("gain", "1").AddParser("number").GetId();
  RegisterShorthand("decorator", "back, floor, edge, exit, picture, around, dim, gain",
                    Rml::ShorthandType::FallThrough);
}

Rml::SharedPtr<Rml::Decorator>
MinimapGroundInstancer::InstanceDecorator(const Rml::String& /*name*/,
                                          const Rml::PropertyDictionary& properties,
                                          const Rml::DecoratorInstancerInterface& /*instancer*/) {
  const auto colour = [&](Rml::PropertyId id, unsigned otherwise) {
    const Rml::Property* property = properties.GetProperty(id);
    return property == nullptr ? otherwise : rgbaOf(property->Get<Rml::Colourb>());
  };
  const auto number = [&](Rml::PropertyId id, float otherwise) {
    const Rml::Property* property = properties.GetProperty(id);
    return property == nullptr ? otherwise : property->Get<float>();
  };
  const MinimapGroundStyle usual;
  return Rml::MakeShared<MinimapDisc>(*state_,
                                      Params{.fill = colour(back_, 0),
                                             .ground = {.floor = colour(floor_, usual.floor),
                                                        .edge = colour(edge_, usual.edge),
                                                        .exit = colour(exit_, usual.exit),
                                                        .picture = number(picture_, usual.picture),
                                                        .around = number(around_, usual.around),
                                                        .gain = number(gain_, usual.gain),
                                                        .dim = number(dim_, usual.dim)},
                                             .ring = std::nullopt});
}

} // namespace dwe::ui
