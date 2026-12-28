#include "markers/DotLayer.hpp"

#include <UiMinimap.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <format>
#include <utility>

#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {
namespace {

bool inDisc(const Rml::Element& element) {
  for (const Rml::Element* parent = element.GetParentNode(); parent != nullptr;
       parent = parent->GetParentNode()) {
    if (parent->GetId() == hud::MinimapFrame) {
      return true;
    }
  }
  return false;
}

// Makes marks in the layer until it has `count`; stops when the layer left its document.
void growLayer(DotLayer& layer, std::size_t count) {
  const DotKind& made = DotKinds.at(layer.kind);
  while (layer.dots.size() < count) {
    Rml::ElementDocument* owner = layer.container->GetOwnerDocument();
    if (owner == nullptr) {
      break;
    }
    Rml::ElementPtr dot = owner->CreateElement("img");
    dot->SetId(std::format("{}{}", made.prefix, layer.dots.size() + 1));
    dot->SetClass("marker", true);
    dot->SetClass(Rml::String{made.className}, true);
    dot->SetProperty("display", "none");
    dot->SetAttribute("src", Rml::String{made.source});
    layer.dots.push_back(layer.container->AppendChild(std::move(dot))->GetObserverPtr());
    layer.shown.emplace_back();
  }
}

} // namespace

std::vector<DotLayer> findDotLayers(const DocumentMap& documents) {
  std::vector<DotLayer> layers;
  for (const auto& [name, document] : documents) {
    for (std::size_t kind = 0; kind < DotKinds.size(); ++kind) {
      Rml::Element* container =
          document.element->GetElementById(Rml::String{DotKinds.at(kind).container});
      if (container == nullptr || !inDisc(*container)) {
        continue;
      }
      DotLayer layer{
          .kind = kind, .container = container->GetObserverPtr(), .dots = {}, .shown = {}};
      for (int child = 0; child < container->GetNumChildren(); ++child) {
        layer.dots.push_back(container->GetChild(child)->GetObserverPtr());
      }
      layer.shown.resize(layer.dots.size());
      layers.push_back(std::move(layer));
    }
  }
  return layers;
}

MarkerState markOnDisc(const MinimapShown& minimap, float x, float z, bool pinned) {
  const MinimapDiscPoint at = locateOnDisc(minimap.centreX, minimap.centreZ,
                                           minimap.stage.viewRadius, x, z, MinimapMarkRim);
  return at.pinned && !pinned ? MarkerState{}
                              : markerAt(0.5F + (at.x / 2.0F), 0.5F + (at.y / 2.0F), 0, at.pinned);
}

std::vector<MarkerState> dotStates(const MinimapShown* minimap,
                                   std::span<const MinimapMarker> points) {
  std::vector<MarkerState> states;
  if (minimap != nullptr) {
    states.reserve(points.size());
    for (const MinimapMarker& point : points) {
      states.push_back(markOnDisc(*minimap, point.x, point.z, false));
    }
  }
  return states;
}

std::vector<MarkerState> dotStates(const MinimapShown* minimap, std::span<const MinimapMark> marks,
                                   MinimapMarkKind kind) {
  std::vector<MarkerState> states;
  if (minimap != nullptr) {
    for (const MinimapMark& mark : marks) {
      if (mark.kind == kind) {
        states.push_back(markOnDisc(*minimap, mark.x, mark.z, mark.pinned));
      }
    }
  }
  return states;
}

void placeDots(std::vector<DotLayer>& layers, std::size_t kind,
               std::span<const MarkerState> states) {
  for (DotLayer& layer : layers) {
    if (layer.kind != kind || !layer.container) {
      continue;
    }
    growLayer(layer, states.size());
    for (std::size_t index = 0; index < layer.dots.size(); ++index) {
      const MarkerState state = index < states.size() ? states[index] : MarkerState{};
      if (layer.shown[index] == state || !layer.dots[index]) {
        continue;
      }
      layer.shown[index] = state;
      showMarker(*layer.dots[index].get(), state, false);
    }
  }
}

} // namespace dwe::ui
