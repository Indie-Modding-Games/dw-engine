#pragma once

#include <UiBackend.hpp>
#include <UiDocumentNames.hpp>

#include <RmlUi/Core/Element.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "document/Document.hpp"
#include "markers/MarkerState.hpp"
#include "markers/MinimapDecorator.hpp"

namespace dwe::ui {

// The kinds of marks the UI makes as many of as the game asks: the enemies' dots and the ground
// items' marks, each in its own layer of the disc.
struct DotKind {
  std::string_view container;
  std::string_view prefix;
  std::string_view className;
  std::string_view source;
};
inline constexpr std::array<DotKind, 2> DotKinds{DotKind{.container = hud::MinimapEnemies,
                                                         .prefix = hud::MinimapEnemyPrefix,
                                                         .className = "enemy",
                                                         .source = "generated:minimap_enemy"},
                                                 DotKind{.container = hud::MinimapItems,
                                                         .prefix = hud::MinimapItemPrefix,
                                                         .className = "item",
                                                         .source = "generated:minimap_item"}};
inline constexpr std::size_t EnemyDots = 0;
inline constexpr std::size_t ItemDots = 1;

// One kind's marks in one document's layer element (DotKind::container): the marks made in it,
// in order, and what each one shows.
struct DotLayer {
  std::size_t kind = EnemyDots;
  Rml::ObserverPtr<Rml::Element> container;
  std::vector<Rml::ObserverPtr<Rml::Element>> dots;
  std::vector<std::optional<MarkerState>> shown;
};

// The layers of the documents, with the marks already made in them. Only a layer inside a
// minimap's disc is one: the options page names its rows after their options, and the rows of
// "minimap-items" and "minimap-enemies" are no layers.
[[nodiscard]] std::vector<DotLayer> findDotLayers(const DocumentMap& documents);

// Where the points stand from the player on the north-up disc; one out of view (farther than
// MinimapEnemyRim) is hidden. None without a minimap.
[[nodiscard]] std::vector<MarkerState> dotStates(const MinimapShown* minimap,
                                                 const MinimapMarker& player,
                                                 std::span<const MinimapMarker> points);

// Each layer of the kind gets as many marks as states, made the first time they are needed, and
// hides the rest.
void placeDots(std::vector<DotLayer>& layers, std::size_t kind,
               std::span<const MarkerState> states);

} // namespace dwe::ui
