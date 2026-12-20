#include "markers/MarkerLayer.hpp"

#include <UiMinimap.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <cmath>

#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {
namespace {

// How far out a partner out of the minimap's view sits, in parts of the disc's radius: on the rim,
// with its marker still whole inside it.
constexpr float PartnerRim = 0.9F;

} // namespace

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
                              const std::optional<MinimapMarker>& marker, float u, float v,
                              bool pinned) {
  MarkerState state;
  if (marker && minimap != nullptr) {
    state = markerAt(
        u, v, std::lround(minimapHeading(marker->facingX, marker->facingZ) * MarkerHeadingSteps),
        pinned);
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
  placeMarker(slots_[0], shown, player, 0.5F, 0.5F, false);
  MinimapDiscPoint at;
  if (partner && shown != nullptr) {
    at = locateOnDisc(player.x, player.z, shown->viewRadius, partner->x, partner->z, PartnerRim);
  }
  placeMarker(slots_[1], shown, partner, 0.5F + (at.x / 2.0F), 0.5F + (at.y / 2.0F), at.pinned);
  placeDots(dotLayers_, EnemyDots, dotStates(shown, player, enemies));
  placeDots(dotLayers_, ItemDots, dotStates(shown, player, items));
}

} // namespace dwe::ui
