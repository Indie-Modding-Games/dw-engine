#pragma once

#include <RmlUi/Core/Decorator.h>

#include <array>
#include <cstddef>
#include <vector>

#include "DiscMesh.hpp"

namespace dwe::ui {

// The rings of the round pieces of a UI, drawn round the disc that fills the element's box and
// outside of it. `disc-band(<inner> <outer> <color> <outer-color>)` is one ring, from one distance
// out of the disc's rim to another, that fades into the second colour when it has one.
// `day-arc(<inner> <outer> <gap> <night> <early> <dawn> <day> <noon> <dusk> <late>)` is the day:
// the sky's colours from midnight at the lower left over noon at the top to midnight at the lower
// right, with `gap` degrees left open at each side of the bottom.
inline constexpr const char* DiscBandDecorator = "disc-band";
inline constexpr const char* DayArcDecorator = "day-arc";

inline constexpr std::size_t SkyColours = 7;

// The pieces of the day's arc for the sky's colours in the order of `day-arc`.
[[nodiscard]] std::vector<ArcPiece> dayArcPieces(const std::array<unsigned, SkyColours>& sky,
                                                 float gap);

class DiscBandInstancer final : public Rml::DecoratorInstancer {
public:
  DiscBandInstancer();

  Rml::SharedPtr<Rml::Decorator>
  InstanceDecorator(const Rml::String& name, const Rml::PropertyDictionary& properties,
                    const Rml::DecoratorInstancerInterface& instancer) override;

private:
  Rml::PropertyId inner_;
  Rml::PropertyId outer_;
  Rml::PropertyId colour_;
  Rml::PropertyId outerColour_;
};

class DayArcInstancer final : public Rml::DecoratorInstancer {
public:
  DayArcInstancer();

  Rml::SharedPtr<Rml::Decorator>
  InstanceDecorator(const Rml::String& name, const Rml::PropertyDictionary& properties,
                    const Rml::DecoratorInstancerInterface& instancer) override;

private:
  Rml::PropertyId inner_;
  Rml::PropertyId outer_;
  Rml::PropertyId gap_;
  std::array<Rml::PropertyId, SkyColours> sky_{};
};

} // namespace dwe::ui
