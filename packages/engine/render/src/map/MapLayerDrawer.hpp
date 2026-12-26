#pragma once

#include <MapBillboards.hpp>
#include <MapColors.hpp>
#include <MapView.hpp>
#include <RenderDrawer.hpp>
#include <RenderMapLayers.hpp>

#include <map/MapContent.hpp>
#include <map/MapDrawKit.hpp>
#include <map/MapHdPass.hpp>
#include <map/MapLayeredPicture.hpp>

#include <cstdint>

namespace dwe::render {

// Draws, after the models, far to near: the markers, the billboards and the depth-layer sprites
// with depth, so they cover the models behind them, then what a map in layers has over them and,
// after that, their see-through part, then black bars where the background does not reach
// (ADR 0020).
class MapLayerDrawer final : public Drawer {
public:
  MapLayerDrawer(MapContent& content, const MapColors& colors, const MapView& view,
                 const MapBillboards& billboards, MapDepthLayers& layers, const MapHdPass& hd,
                 MapLayeredPicture& layered, MapDrawKit& kit)
      : content_(&content), colors_(&colors), view_(&view), billboards_(&billboards),
        layers_(&layers), hd_(&hd), layered_(&layered), kit_(&kit) {}

  void draw(DrawContext& context) override;

private:
  void addMarkers(const MapCamera& camera);
  void addDepthLayers(const MapCamera& camera, const MapHdSampling& hd);
  void addLayerQuad(const DepthLayerQuad& quad, const assets::MapSpriteSheet::Placement& placement,
                    const MapCamera& camera, const MapHdSampling& hd);
  // HD scenery: a cut-out of the background takes its colours from the background under it; any
  // other sprite smooths its own texels, inside its rectangle of the sheet.
  [[nodiscard]] QuadSampling layerSampling(const DepthLayerQuad& quad,
                                           const assets::MapSpriteSheet::Placement& placement,
                                           const MapHdSampling& hd);
  void addBars(const MapCamera& camera);
  void submit(DrawContext& context, const MapHdSampling& hd, std::uint32_t barsStart);
  [[nodiscard]] bool layersShown() const;
  void drawLayered(DrawContext& context, const MapHdSampling& hd);

  MapContent* content_;
  const MapColors* colors_;
  const MapView* view_;
  const MapBillboards* billboards_;
  MapDepthLayers* layers_;
  const MapHdPass* hd_;
  MapLayeredPicture* layered_;
  MapDrawKit* kit_;
};

} // namespace dwe::render
