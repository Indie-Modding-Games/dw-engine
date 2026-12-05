#pragma once

#include <Renderer.hpp>

#include <map/MapPipelines.hpp>
#include <map/MapQuads.hpp>

namespace dwe::render {

// What the map's drawers share: the renderer, map.slang's pipelines, the black texture the bars
// are drawn with and the frame's quads (each drawer starts them anew).
struct MapDrawKit {
  Renderer& renderer;
  MapPipelines pipelines;
  TextureId black;
  MapQuads quads;
};

} // namespace dwe::render
