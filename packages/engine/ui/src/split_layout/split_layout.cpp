#include "split_layout.hpp"

#include <RmlUi/Core/Element.h>

#include <array>
#include <format>
#include <utility>

#include "split_layout_constants.hpp"

namespace dwe::ui {

namespace {

Rml::String pixels(int value) {
  return std::vformat(PixelsFormat, std::make_format_args(value));
}

} // namespace

void SplitLayout::apply(Rml::Element& document, std::string_view name, bool modal, int windowWidth,
                        std::optional<Placement>& placed) const {
  const std::array flags{std::pair{DsAttribute, active()}, std::pair{FanAttribute, touchFan_}};
  for (const auto& [attribute, on] : flags) {
    setFlag(document, attribute, on);
  }
  const std::optional<Placement> placement = placementOf(name, modal, windowWidth);
  if (placement == placed) {
    return;
  }
  placed = placement;
  setFlag(document, PanelAttribute, placement && placement->inPanel);
  place(document, placement);
}

std::optional<Placement> SplitLayout::placementOf(std::string_view name, bool modal,
                                                  int windowWidth) const {
  if (!active()) {
    return std::nullopt;
  }
  if (modal || name == panelHome_) {
    return Placement{.top = split_.panelTop,
                     .height = split_.panelHeight,
                     .width = windowWidth,
                     .inPanel = true};
  }
  return Placement{.top = 0, .height = split_.gameHeight, .width = windowWidth, .inPanel = false};
}

void SplitLayout::setFlag(Rml::Element& element, std::string_view attribute, bool on) {
  const Rml::String name{attribute};
  if (on == element.HasAttribute(name)) {
    return;
  }
  if (on) {
    element.SetAttribute(name, Rml::String{FlagOn});
  } else {
    element.RemoveAttribute(name);
  }
}

void SplitLayout::place(Rml::Element& element, const std::optional<Placement>& placement) {
  if (!placement) {
    for (const std::string_view property : PlacedProperties) {
      element.RemoveProperty(Rml::String{property});
    }
    return;
  }
  element.SetProperty(Rml::String{LeftProperty}, pixels(0));
  element.SetProperty(Rml::String{TopProperty}, pixels(placement->top));
  element.SetProperty(Rml::String{HeightProperty}, pixels(placement->height));
  element.SetProperty(Rml::String{WidthProperty}, pixels(placement->width));
}

} // namespace dwe::ui
