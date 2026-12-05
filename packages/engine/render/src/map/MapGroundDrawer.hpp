#pragma once

#include <MapBillboards.hpp>
#include <MapColors.hpp>
#include <MapView.hpp>
#include <RenderDrawer.hpp>

#include <map/MapContent.hpp>
#include <map/MapDrawKit.hpp>

namespace dwe::render {

// Sprites are sampled nearest: blending a texel with a transparent or STP neighbour would mix that
// colour in and leave a dark fringe that passes the alpha test. A huge pixelsPerTexel makes
// map.slang's blend a step.
inline constexpr float NearestSampling = 1.0e6F;

// Draws the billboards on the ground (MapBillboards::setGround) right after the background, before
// the models.
class MapGroundDrawer final : public Drawer {
public:
  MapGroundDrawer(const MapContent& content, const MapColors& colors, const MapView& view,
                  const MapBillboards& billboards, MapDrawKit& kit)
      : content_(&content), colors_(&colors), view_(&view), billboards_(&billboards), kit_(&kit) {}

  void draw(DrawContext& context) override;

private:
  const MapContent* content_;
  const MapColors* colors_;
  const MapView* view_;
  const MapBillboards* billboards_;
  MapDrawKit* kit_;
};

} // namespace dwe::render
