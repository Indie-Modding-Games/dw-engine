#pragma once

#include "core/settings/CardFiguresOptions.hpp"
#include "core/settings/CardMotionOptions.hpp"
#include "core/settings/MapLayersOptions.hpp"
#include "core/settings/NeedBubbleOptions.hpp"
#include "core/settings/NotebookStyleOptions.hpp"
#include "core/settings/OptionContext.hpp"
#include "core/settings/StyleOptions.hpp"

namespace dwe::app {

// The options that choose between two or more drawings of one thing: the maps, what their layers
// do, the item icons, the partner's need bubble and how the duel's cards move.
struct DrawnStyleOptions {
  explicit DrawnStyleOptions(const OptionContext& context)
      : styles{context}, mapLayers{context}, needBubble{context}, cardMotion{context},
        cardFigures{context}, notebook{context} {}

  void publish() {
    styles.publish();
    mapLayers.publish();
    needBubble.publish();
    cardMotion.publish();
    cardFigures.publish();
    notebook.publish();
  }

  StyleOptions styles;
  MapLayersOptions mapLayers;
  NeedBubbleOptions needBubble;
  CardMotionOptions cardMotion;
  CardFiguresOptions cardFigures;
  NotebookStyleOptions notebook;
};

} // namespace dwe::app
