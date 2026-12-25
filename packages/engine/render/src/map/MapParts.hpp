#pragma once

#include <MapBillboards.hpp>
#include <MapColors.hpp>
#include <MapHdScenery.hpp>
#include <MapLiving.hpp>
#include <MapView.hpp>
#include <RenderMapLayers.hpp>

#include <map/MapBackgroundDrawer.hpp>
#include <map/MapFrontDrawer.hpp>
#include <map/MapGroundDrawer.hpp>
#include <map/MapHdDrawer.hpp>
#include <map/MapLayerDrawer.hpp>

namespace dwe::render {

// The pieces of a MapRenderer, wired together: what a map shows, how HD scenery draws it and the
// drawers of its passes.
struct MapParts {
  MapParts(Renderer& renderer, MapPipelines pipelines, MapLayeredPipelines layeredPipelines,
           TextureId black)
      : kit{.renderer = renderer, .pipelines = std::move(pipelines), .black = black, .quads = {}},
        content(renderer), colors(renderer), billboards(renderer), hdTarget(renderer),
        resolved(renderer), upscale(renderer, hdTarget), living(renderer),
        layered(renderer, std::move(layeredPipelines), living),
        hd(content, colors, hdTarget, resolved, upscale, layered), hdDrawer({.content = content,
                                                                             .colors = colors,
                                                                             .view = view,
                                                                             .hd = hd,
                                                                             .target = hdTarget,
                                                                             .upscale = upscale,
                                                                             .layered = layered,
                                                                             .kit = kit}),
        scenery(hd, upscale, hdDrawer), background(content, colors, view, hd, kit),
        ground(content, colors, view, billboards, kit),
        foreground(content, colors, view, billboards, layers, hd, layered, kit),
        front(colors, view, layered) {}

  MapDrawKit kit;
  MapContent content;
  MapColors colors;
  MapView view;
  MapBillboards billboards;
  MapDepthLayers layers;
  MapHdTarget hdTarget;
  MapResolvedColors resolved;
  MapHdUpscale upscale;
  MapLiving living;
  MapLayeredPicture layered;
  MapHdPass hd;
  MapHdDrawer hdDrawer;
  MapHdScenery scenery;
  MapBackgroundDrawer background;
  MapGroundDrawer ground;
  MapLayerDrawer foreground;
  MapFrontDrawer front;
};

} // namespace dwe::render
