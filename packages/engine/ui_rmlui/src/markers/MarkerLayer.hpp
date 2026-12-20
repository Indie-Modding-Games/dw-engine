#pragma once

#include <UiBackend.hpp>
#include <UiDocumentNames.hpp>

#include <RmlUi/Core/Element.h>

#include <array>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "document/Document.hpp"
#include "markers/DotLayer.hpp"
#include "markers/MarkerState.hpp"
#include "markers/MinimapDecorator.hpp"

namespace dwe::ui {

// The marks on the minimap's disc in every document that has one: the player's and the partner's
// markers and the layers of dots. The disc follows the player, north-up: the player stays in its
// middle and the partner goes where it stands from the player, pinned to the rim when it is out of
// view.
class MarkerLayer {
public:
  // The documents changed: the marks' elements are found again before they are placed next.
  void markStale() { stale_ = true; }
  // The minimap changed: every mark is written again.
  void forgetShown();
  void place(const DocumentMap& documents, MinimapDecorator& minimap, const MinimapMarker& player,
             const std::optional<MinimapMarker>& partner, std::span<const MinimapMarker> enemies,
             std::span<const MinimapMarker> items);

private:
  struct Slot {
    std::string_view id;
    std::vector<Rml::ObserverPtr<Rml::Element>> elements;
    std::optional<MarkerState> shown;
  };

  void find(const DocumentMap& documents);
  static void placeMarker(Slot& slot, const MinimapShown* minimap,
                          const std::optional<MinimapMarker>& marker, float u, float v,
                          bool pinned);

  std::array<Slot, 2> slots_{Slot{.id = hud::MinimapPlayer, .elements = {}, .shown = {}},
                             Slot{.id = hud::MinimapPartner, .elements = {}, .shown = {}}};
  std::vector<DotLayer> dotLayers_;
  bool stale_ = true;
};

} // namespace dwe::ui
