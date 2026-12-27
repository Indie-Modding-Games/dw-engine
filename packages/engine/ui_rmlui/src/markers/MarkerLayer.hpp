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
// markers and the layers of dots, each where it stands on the part of the map the disc shows. The
// partner waits on the rim when it is out of view.
class MarkerLayer {
public:
  // The documents changed: the marks' elements are found again before they are placed next.
  void markStale() { stale_ = true; }
  // The minimap changed: every mark is written again.
  void forgetShown();
  void place(const DocumentMap& documents, MinimapDecorator& minimap, const MinimapMarker& player,
             const std::optional<MinimapMarker>& partner, std::span<const MinimapMarker> enemies,
             std::span<const MinimapMarker> items);

  // The marks of the people and the ways out, shown the next time the marks are placed.
  void setMarks(std::span<const MinimapMark> marks) { marks_.assign_range(marks); }

private:
  struct Slot {
    std::string_view id;
    std::vector<Rml::ObserverPtr<Rml::Element>> elements;
    std::optional<MarkerState> shown;
  };

  void find(const DocumentMap& documents);
  static void placeMarker(Slot& slot, const MinimapShown* minimap,
                          const std::optional<MinimapMarker>& marker);

  std::array<Slot, 2> slots_{Slot{.id = hud::MinimapPlayer, .elements = {}, .shown = {}},
                             Slot{.id = hud::MinimapPartner, .elements = {}, .shown = {}}};
  std::vector<DotLayer> dotLayers_;
  std::vector<MinimapMark> marks_;
  bool stale_ = true;
};

} // namespace dwe::ui
