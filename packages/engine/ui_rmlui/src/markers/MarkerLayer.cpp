#include "markers/MarkerLayer.hpp"

#include <UiMinimap.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {
void MarkerLayer::forgetShown() {
  for (Slot& slot : slots_) {
    slot.shown.reset();
  }
  for (DotLayer& layer : dotLayers_) {
    std::ranges::fill(layer.shown, std::nullopt);
  }
}

void MarkerLayer::find(const DocumentMap& documents) {
  for (Slot& slot : slots_) {
    slot.elements.clear();
    slot.shown.reset();
    for (const auto& [name, document] : documents) {
      if (Rml::Element* element = document.element->GetElementById(Rml::String{slot.id})) {
        slot.elements.push_back(element->GetObserverPtr());
      }
    }
  }
  // A document that stayed keeps the marks made in it: they are found again, in their order.
  dotLayers_ = findDotLayers(documents);
  stale_ = false;
}

void MarkerLayer::placeMarker(Slot& slot, const MinimapShown* minimap,
                              const std::optional<MinimapMarker>& marker) {
  MarkerState state;
  if (marker && minimap != nullptr) {
    state = markOnDisc(*minimap, marker->x, marker->z, true);
    state.heading =
        std::lround(minimapHeading(marker->facingX, marker->facingZ) * MarkerHeadingSteps);
  }
  if (slot.shown == state) {
    return;
  }
  slot.shown = state;
  for (const Rml::ObserverPtr<Rml::Element>& element : slot.elements) {
    if (element) {
      showMarker(*element.get(), state, true);
    }
  }
}

void MarkerLayer::place(const DocumentMap& documents, MinimapDecorator& minimap,
                        const MinimapMarker& player, const std::optional<MinimapMarker>& partner,
                        std::span<const MinimapMarker> enemies,
                        std::span<const MinimapMarker> items) {
  if (stale_) {
    find(documents);
  }
  minimap.follow(player);
  const MinimapShown* shown = minimap.shown();
  placeMarker(slots_[0], shown, player);
  placeMarker(slots_[1], shown, partner);
  placeDots(dotLayers_, EnemyDots, dotStates(shown, enemies));
  placeDots(dotLayers_, ItemDots, dotStates(shown, items));
  for (const auto& [kind, layer] : {std::pair{MinimapMarkKind::Door, DoorDots},
                                    {MinimapMarkKind::Talker, TalkerDots},
                                    {MinimapMarkKind::Shop, ShopDots}}) {
    placeDots(dotLayers_, layer, dotStates(shown, marks_, kind));
  }
}

} // namespace dwe::ui
