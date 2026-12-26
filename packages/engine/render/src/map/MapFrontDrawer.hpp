#pragma once

#include <MapColors.hpp>
#include <MapView.hpp>
#include <RenderDrawer.hpp>

#include <map/MapLayeredPicture.hpp>

namespace dwe::render {

// Draws what a map in layers has in front of every character: its near planes and loose points.
class MapFrontDrawer final : public Drawer {
public:
  MapFrontDrawer(const MapColors& colors, const MapView& view, MapLayeredPicture& layered)
      : colors_(&colors), view_(&view), layered_(&layered) {}

  void draw(DrawContext& context) override {
    if (layered_->loaded() && !view_->staged()) {
      layered_->drawFront(context, view_->mapCamera(), colors_->shade());
    }
  }

private:
  const MapColors* colors_;
  const MapView* view_;
  MapLayeredPicture* layered_;
};

} // namespace dwe::render
