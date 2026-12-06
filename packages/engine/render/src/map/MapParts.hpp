#pragma once

#include <MapBillboards.hpp>
#include <MapColors.hpp>
#include <MapHdScenery.hpp>
#include <MapView.hpp>
#include <RenderMapLayers.hpp>

#include <map/MapBackgroundDrawer.hpp>
#include <map/MapGroundDrawer.hpp>
#include <map/MapHdDrawer.hpp>
#include <map/MapLayerDrawer.hpp>

namespace dwe::render {

// The pieces of a MapRenderer, wired together: what a map shows, how HD scenery draws it and the
// drawers of its passes.
struct MapParts {
  MapParts(Renderer& renderer, MapPipelines pipelines, TextureId black)
      : kit{.renderer = renderer, .pipelines = std::move(pipelines), .black = black, .quads = {}},
        content(renderer), colors(renderer), billboards(renderer), hdTarget(renderer),
        resolved(renderer), upscale(renderer, hdTarget),
        hd(content, colors, hdTarget, resolved, upscale), hdDrawer({.content = content,
                                                                    .colors = colors,
                                                                    .view = view,
                                                                    .hd = hd,
                                                                    .target = hdTarget,
                                                                    .upscale = upscale,
                                                                    .kit = kit}),
        scenery(hd, upscale, hdDrawer), background(content, colors, view, hd, kit),
        ground(content, colors, view, billboards, kit),
        foreground(content, colors, view, billboards, layers, hd, kit) {}

  MapDrawKit kit;
  MapContent content;
  MapColors colors;
  MapView view;
  MapBillboards billboards;
  MapDepthLayers layers;
  MapHdTarget hdTarget;
  MapResolvedColors resolved;
  MapHdUpscale upscale;
  MapHdPass hd;
  MapHdDrawer hdDrawer;
  MapHdScenery scenery;
  MapBackgroundDrawer background;
  MapGroundDrawer ground;
  MapLayerDrawer foreground;
};

} // namespace dwe::render
