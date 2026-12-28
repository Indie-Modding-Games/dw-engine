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

// The kinds of marks the UI makes as many of as the game asks, each in its own layer of the disc.
struct DotKind {
  std::string_view container;
  std::string_view prefix;
  std::string_view className;
  std::string_view source;
};
inline constexpr std::array<DotKind, 5> DotKinds{DotKind{.container = hud::MinimapEnemies,
                                                         .prefix = hud::MinimapEnemyPrefix,
                                                         .className = "enemy",
                                                         .source = "generated:minimap_enemy"},
                                                 DotKind{.container = hud::MinimapItems,
                                                         .prefix = hud::MinimapItemPrefix,
                                                         .className = "item",
                                                         .source = "generated:minimap_item"},
                                                 DotKind{.container = hud::MinimapDoors,
                                                         .prefix = hud::MinimapDoorPrefix,
                                                         .className = "door",
                                                         .source = "generated:minimap_door"},
                                                 DotKind{.container = hud::MinimapTalkers,
                                                         .prefix = hud::MinimapTalkerPrefix,
                                                         .className = "talker",
                                                         .source = "generated:minimap_talker"},
                                                 DotKind{.container = hud::MinimapShops,
                                                         .prefix = hud::MinimapShopPrefix,
                                                         .className = "shop",
                                                         .source = "generated:minimap_shop"}};
inline constexpr std::size_t EnemyDots = 0;
inline constexpr std::size_t ItemDots = 1;
inline constexpr std::size_t DoorDots = 2;
inline constexpr std::size_t TalkerDots = 3;
inline constexpr std::size_t ShopDots = 4;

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

// Where a place of the world falls on the disc; out of view (MinimapMarkRim) it waits on the rim
// when `pinned`, and is hidden when not.
[[nodiscard]] MarkerState markOnDisc(const MinimapShown& minimap, float x, float z, bool pinned);

// The marks of the points, and those of one kind of `marks`. None without a minimap.
[[nodiscard]] std::vector<MarkerState> dotStates(const MinimapShown* minimap,
                                                 std::span<const MinimapMarker> points);
[[nodiscard]] std::vector<MarkerState>
dotStates(const MinimapShown* minimap, std::span<const MinimapMark> marks, MinimapMarkKind kind);

// Each layer of the kind gets as many marks as states, made the first time they are needed, and
// hides the rest.
void placeDots(std::vector<DotLayer>& layers, std::size_t kind,
               std::span<const MarkerState> states);

} // namespace dwe::ui
