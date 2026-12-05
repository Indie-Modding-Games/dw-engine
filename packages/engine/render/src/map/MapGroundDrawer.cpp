#include <map/MapBillboardQuads.hpp>
#include <map/MapGroundDrawer.hpp>

namespace dwe::render {

void MapGroundDrawer::draw(DrawContext& context) {
  if (!content_->loaded() || view_->staged() || billboards_->ground().empty()) {
    return;
  }
  MapQuads& quads = kit_->quads;
  quads.clear();
  for (const MapBillboard& billboard : billboards_->ground()) {
    addBillboard(quads, *billboards_, billboard, view_->mapCamera());
  }
  if (quads.empty()) {
    return;
  }
  const auto upload = quads.upload(context);
  if (!upload) {
    return;
  }
  rhi::CommandList& commands = context.commands();
  commands.bindVertexBuffer(*upload);
  quads.drawRuns(commands, kit_->pipelines,
                 colorPush(*colors_, NearestSampling, colors_->fade().progress()));
}

} // namespace dwe::render
