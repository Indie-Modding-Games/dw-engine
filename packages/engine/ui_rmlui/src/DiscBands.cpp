#include "DiscBands.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/PropertyDictionary.h>
#include <RmlUi/Core/RenderManager.h>

#include <functional>
#include <optional>
#include <utility>

namespace dwe::ui {
namespace {

using AddShape = std::function<void(Rml::Mesh&, const Disc&, float inner, float outer, float)>;

// From where to where out of the disc's rim a shape goes.
struct Reach {
  Rml::NumericValue inner;
  Rml::NumericValue outer;
};

std::optional<Reach> reachOf(const Rml::PropertyDictionary& properties, Rml::PropertyId inner,
                             Rml::PropertyId outer) {
  const Rml::Property* from = properties.GetProperty(inner);
  const Rml::Property* to = properties.GetProperty(outer);
  if (from == nullptr || to == nullptr) {
    return std::nullopt;
  }
  return Reach{.inner = from->GetNumericValue(), .outer = to->GetNumericValue()};
}

// A shape round the element's disc that never changes while its box and opacity stay.
class DiscShape final : public Rml::Decorator {
public:
  DiscShape(Reach reach, AddShape add) : reach_{reach}, add_{std::move(add)} {}

  Rml::DecoratorDataHandle GenerateElementData(Rml::Element* element,
                                               Rml::BoxArea paintArea) const override {
    const std::optional<Disc> disc = discIn(*element, paintArea);
    return disc ? shapeRound(*element, *disc) : Rml::Decorator::INVALID_DECORATORDATAHANDLE;
  }

  void ReleaseElementData(Rml::DecoratorDataHandle handle) const override {
    delete reinterpret_cast<Rml::Geometry*>(handle);
  }

  void RenderElement(Rml::Element* element, Rml::DecoratorDataHandle handle) const override {
    reinterpret_cast<Rml::Geometry*>(handle)->Render(
        element->GetAbsoluteOffset(Rml::BoxArea::Border));
  }

private:
  [[nodiscard]] Rml::DecoratorDataHandle shapeRound(Rml::Element& element, const Disc& disc) const {
    Rml::Mesh mesh;
    add_(mesh, disc, element.ResolveLength(reach_.inner), element.ResolveLength(reach_.outer),
         element.GetComputedValues().opacity());
    return reinterpret_cast<Rml::DecoratorDataHandle>(
        new Rml::Geometry{element.GetRenderManager()->MakeGeometry(std::move(mesh))});
  }

  Reach reach_;
  AddShape add_;
};

// The hours of the day each colour of the sky is reached at, by its place in `day-arc`.
struct SkyHour {
  float hour = 0.0F;
  std::size_t colour = 0;
};
constexpr std::array<SkyHour, 9> SkyHours{
    SkyHour{.hour = 0.0F, .colour = 0},  SkyHour{.hour = 4.5F, .colour = 1},
    SkyHour{.hour = 6.0F, .colour = 2},  SkyHour{.hour = 8.0F, .colour = 3},
    SkyHour{.hour = 12.0F, .colour = 4}, SkyHour{.hour = 16.0F, .colour = 3},
    SkyHour{.hour = 18.0F, .colour = 5}, SkyHour{.hour = 20.0F, .colour = 6},
    SkyHour{.hour = 24.0F, .colour = 0}};
constexpr float HalfTurn = 180.0F;

} // namespace

std::vector<ArcPiece> dayArcPieces(const std::array<unsigned, SkyColours>& sky, float gap) {
  const float from = gap - HalfTurn;
  const float hour = 2.0F * (HalfTurn - gap) / SkyHours.back().hour;
  std::vector<ArcPiece> pieces;
  for (std::size_t index = 0; index + 1 < SkyHours.size(); ++index) {
    const SkyHour& start = SkyHours.at(index);
    const SkyHour& end = SkyHours.at(index + 1);
    pieces.push_back({.from = from + (start.hour * hour),
                      .to = from + (end.hour * hour),
                      .fromColour = sky.at(start.colour),
                      .toColour = sky.at(end.colour)});
  }
  return pieces;
}

DiscBandInstancer::DiscBandInstancer() {
  inner_ = RegisterProperty("inner", "0dp").AddParser("length").GetId();
  outer_ = RegisterProperty("outer", "1dp").AddParser("length").GetId();
  colour_ = RegisterProperty("inner-color", "#000").AddParser("color").GetId();
  // With no second colour the band is of the first one alone.
  outerColour_ = RegisterProperty("outer-color", "none")
                     .AddParser("keyword", "none")
                     .AddParser("color")
                     .GetId();
  RegisterShorthand("decorator", "inner, outer, inner-color, outer-color",
                    Rml::ShorthandType::FallThrough);
}

Rml::SharedPtr<Rml::Decorator>
DiscBandInstancer::InstanceDecorator(const Rml::String& /*name*/,
                                     const Rml::PropertyDictionary& properties,
                                     const Rml::DecoratorInstancerInterface& /*instancer*/) {
  const std::optional<Reach> reach = reachOf(properties, inner_, outer_);
  const Rml::Property* colour = properties.GetProperty(colour_);
  const Rml::Property* second = properties.GetProperty(outerColour_);
  if (!reach || colour == nullptr) {
    return nullptr;
  }
  const unsigned from = rgbaOf(colour->Get<Rml::Colourb>());
  const unsigned to = second != nullptr && second->unit == Rml::Unit::COLOUR
                          ? rgbaOf(second->Get<Rml::Colourb>())
                          : from;
  return Rml::MakeShared<DiscShape>(
      *reach, [from, to](Rml::Mesh& mesh, const Disc& disc, float start, float end, float opacity) {
        addBand(mesh, disc, {.inner = start, .outer = end, .innerColour = from, .outerColour = to},
                opacity);
      });
}

DayArcInstancer::DayArcInstancer() {
  inner_ = RegisterProperty("inner", "2dp").AddParser("length").GetId();
  outer_ = RegisterProperty("outer", "7dp").AddParser("length").GetId();
  gap_ = RegisterProperty("gap", "48").AddParser("number").GetId();
  constexpr std::array<std::pair<const char*, const char*>, SkyColours> Sky{
      std::pair{"night", "#1c2a5e"}, {"early", "#2b3f86"}, {"dawn", "#e58a4a"}, {"day", "#7cc7f2"},
      {"noon", "#a8e2ff"},           {"dusk", "#ee8a45"},  {"late", "#3a3f86"}};
  for (std::size_t index = 0; index < Sky.size(); ++index) {
    sky_.at(index) =
        RegisterProperty(Sky.at(index).first, Sky.at(index).second).AddParser("color").GetId();
  }
  RegisterShorthand("decorator", "inner, outer, gap, night, early, dawn, day, noon, dusk, late",
                    Rml::ShorthandType::FallThrough);
}

Rml::SharedPtr<Rml::Decorator>
DayArcInstancer::InstanceDecorator(const Rml::String& /*name*/,
                                   const Rml::PropertyDictionary& properties,
                                   const Rml::DecoratorInstancerInterface& /*instancer*/) {
  const std::optional<Reach> reach = reachOf(properties, inner_, outer_);
  const Rml::Property* gap = properties.GetProperty(gap_);
  if (!reach || gap == nullptr) {
    return nullptr;
  }
  std::array<unsigned, SkyColours> sky{};
  for (std::size_t index = 0; index < sky.size(); ++index) {
    if (const Rml::Property* colour = properties.GetProperty(sky_.at(index))) {
      sky.at(index) = rgbaOf(colour->Get<Rml::Colourb>());
    }
  }
  return Rml::MakeShared<DiscShape>(
      *reach, [pieces = dayArcPieces(sky, gap->Get<float>())](
                  Rml::Mesh& mesh, const Disc& disc, float start, float end, float opacity) {
        for (const ArcPiece& piece : pieces) {
          addArc(mesh, disc, start, end, piece, opacity);
        }
      });
}

} // namespace dwe::ui
