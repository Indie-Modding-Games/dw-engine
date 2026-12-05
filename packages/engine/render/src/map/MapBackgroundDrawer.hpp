#pragma once

#include <MapColors.hpp>
#include <MapView.hpp>
#include <RenderDrawer.hpp>

#include <map/MapContent.hpp>
#include <map/MapDrawKit.hpp>
#include <map/MapHdPass.hpp>

namespace dwe::render {

// Draws a field map's prerendered background, in the palette shown now; before the frame's passes
// it sizes and centres the cameras and gets HD scenery ready.
class MapBackgroundDrawer final : public Drawer {
public:
  MapBackgroundDrawer(const MapContent& content, const MapColors& colors, MapView& view,
                      MapHdPass& hd, MapDrawKit& kit)
      : content_(&content), colors_(&colors), view_(&view), hd_(&hd), kit_(&kit) {}

  void prepare(PrepareContext& context) override;
  void draw(DrawContext& context) override;

private:
  const MapContent* content_;
  const MapColors* colors_;
  MapView* view_;
  MapHdPass* hd_;
  MapDrawKit* kit_;
};

} // namespace dwe::render
