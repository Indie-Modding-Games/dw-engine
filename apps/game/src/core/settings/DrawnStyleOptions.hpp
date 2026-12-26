#pragma once

#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/NeedBubbleOptions.hpp"
#include "core/settings/OptionContext.hpp"
#include "core/settings/StyleOptions.hpp"

namespace dwe::app {

// The options that choose between two or more drawings of one thing: the maps, what their layers
// do, the item icons and the partner's need bubble.
struct DrawnStyleOptions {
  explicit DrawnStyleOptions(const OptionContext& context)
      : styles{context}, mapLayers{context}, needBubble{context} {}

  void publish() {
    styles.publish();
    mapLayers.publish();
    needBubble.publish();
  }

  StyleOptions styles;
  MapLayersOptions mapLayers;
  NeedBubbleOptions needBubble;
};

} // namespace dwe::app
