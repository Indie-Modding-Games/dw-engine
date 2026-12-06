#include <map/MapBackgroundDrawer.hpp>

namespace dwe::render {

void MapBackgroundDrawer::prepare(PrepareContext& context) {
  if (!content_->loaded()) {
    return;
  }
  const rhi::Extent extent = context.extent();
  view_->prepare({static_cast<float>(extent.width), static_cast<float>(extent.height)});
  if (hd_->active() && !view_->staged()) {
    hd_->prepare(extent, view_->mapCamera());
  }
}

void MapBackgroundDrawer::draw(DrawContext& context) {
  if (!content_->loaded() || view_->staged()) {
    return;
  }
  // HD scenery: what the background pass filtered this frame, else the filter on the fly.
  const MapHdSampling hd = hd_->sampling(context.extent());
  const glm::vec2 size = content_->backgroundSize();
  QuadSampling sampling;
  if (hd.screen) {
    sampling.mode = Sampling::Screen;
  } else if (hd.smooth) {
    sampling = {.mode = Sampling::Smooth, .rect = {0.0F, 0.0F, size - 1.0F}};
  }
  const MapCamera& camera = view_->mapCamera();
  MapQuads& quads = kit_->quads;
  quads.clear();
  quads.add({.corners = backgroundCorners(camera, {0.0F, 0.0F}, size, MapFarClip),
             .uvMin = {0.0F, 0.0F},
             .uvMax = {1.0F, 1.0F},
             .textures = hd.smooth ? glm::uvec2{hd.colors.index, NoPalette}
                                   : glm::uvec2{content_->backgroundIndices().index,
                                                colors_->texture().index},
             .color = glm::vec4{glm::vec3{colors_->shade()}, 1.0F},
             .sampling = sampling});
  const auto upload = quads.upload(context);
  if (!upload) {
    return;
  }
  MapPush push = colorPush(*colors_, camera.scale(), colors_->fade().shown());
  push.texels = static_cast<std::uint32_t>(TexelFilter::All);
  push.screen = hd.screenTexture;
  push.screenShiftX = hd.screenShift.x;
  push.screenShiftY = hd.screenShift.y;
  rhi::CommandList& commands = context.commands();
  commands.bindPipeline(kit_->pipelines.background);
  commands.pushConstants(withGrade(push, colors_->grade()));
  commands.bindVertexBuffer(*upload);
  commands.draw(quads.size());
}

} // namespace dwe::render
