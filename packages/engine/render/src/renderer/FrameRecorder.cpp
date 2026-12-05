#include <RenderCamera.hpp>
#include <RenderScreenTarget.hpp>

#include <renderer/FrameRecorder.hpp>

#include <algorithm>

namespace dwe::render {

namespace {

rhi::Extent regionExtent(const FrameDesc& frame, rhi::Extent extent) {
  if (!frame.region) {
    return extent;
  }
  return {.width = std::min(frame.region->width, extent.width),
          .height = std::min(frame.region->height, extent.height)};
}

void prepareAll(std::span<Drawer* const> drawers, PrepareContext& context) {
  for (Drawer* drawer : drawers) {
    drawer->prepare(context);
  }
}

void drawAll(std::span<Drawer* const> drawers, DrawContext& context, rhi::Extent extent) {
  for (Drawer* drawer : drawers) {
    context.commands().setViewport(fullViewport(extent));
    context.commands().setScissor(fullRect(extent));
    drawer->draw(context);
  }
}

} // namespace

FrameRecorder::FrameRecorder(RendererParts& parts, rhi::CommandList& commands,
                             const rhi::Frame& begun, const FrameDesc& frame)
    : parts_(&parts), commands_(&commands), begun_(&begun), frame_(&frame),
      extent_{.width = begun.extent.width, .height = begun.extent.height},
      gameExtent_(regionExtent(frame, extent_)),
      sceneExtent_(sceneTargetExtent(gameExtent_, frame.sceneScale)), post_(frame.post) {
  if (post_ == nullptr && sceneExtent_ != gameExtent_) {
    post_ = parts.stretch.drawer();
  }
  drawnExtent_ = post_ != nullptr ? sceneExtent_ : extent_;
}

void FrameRecorder::prepare() {
  rhi::UploadRing& upload = parts_->upload;
  PrepareContext scene{upload, post_ != nullptr ? sceneExtent_ : gameExtent_};
  prepareAll(frame_->scene, scene);
  PrepareContext game{upload, gameExtent_};
  prepareAll(frame_->ui, game);
  PrepareContext screen{upload, extent_};
  prepareAll(frame_->screen, screen);
  if (post_ != nullptr) {
    post_->prepare(game);
  }
  for (const TextureScene& textureScene : frame_->textureScenes) {
    parts_->sceneTextures.prepare(upload, textureScene);
  }
}

void FrameRecorder::record() {
  for (const TextureScene& scene : frame_->textureScenes) {
    parts_->sceneTextures.draw(*commands_, parts_->upload, scene, parts_->multisampling);
  }
  const rhi::Image* sceneColor = drawScene();
  if (sceneColor != nullptr) {
    drawPost(*sceneColor);
  }
  drawUi();
}

bool FrameRecorder::multisampled() {
  if (!parts_->multisampling) {
    return false;
  }
  parts_->multisampling = parts_->frameTargets.multisampled(drawnExtent_);
  return parts_->multisampling;
}

// Multisampled, the scene draws into targets of its own, averaged into the frame (or the post
// pass's texture) at the end of its pass. With a post drawer the scene goes into a texture, which
// the post pass draws into the window.
const rhi::Image* FrameRecorder::drawScene() {
  FrameTargets& targets = parts_->frameTargets;
  const bool msaa = multisampled();
  const rhi::Image* depth = msaa ? &targets.msaaDepth() : targets.depth(drawnExtent_);
  const rhi::Image* sceneColor =
      post_ != nullptr && depth != nullptr ? targets.sceneColor(drawnExtent_) : nullptr;
  if (depth != nullptr) {
    commands_->prepareDepthTarget(*depth);
  }
  if (sceneColor != nullptr) {
    commands_->prepareSampledTarget(*sceneColor);
  }
  const VkImageView frameView = sceneColor != nullptr ? sceneColor->view() : begun_->view;
  if (msaa) {
    commands_->prepareColorTarget(targets.msaaColor());
  }
  commands_->beginRendering(
      {.extent = sceneColor != nullptr ? drawnExtent_ : extent_,
       .color = {.view = msaa ? targets.msaaColor().view() : frameView,
                 .clear = frame_->clearColor,
                 .resolve = msaa ? frameView : VK_NULL_HANDLE},
       .depth = {.view = depth != nullptr ? depth->view() : VK_NULL_HANDLE, .clear = 1.0F},
       .samples = msaa ? parts_->formats.samples : 1U});
  // Without a depth target the scene's pipelines cannot draw; the frame still clears and shows the
  // UI.
  if (depth != nullptr) {
    drawSceneDrawers(sceneColor != nullptr);
  }
  commands_->endRendering();
  return sceneColor;
}

void FrameRecorder::drawSceneDrawers(bool scaled) {
  const rhi::Extent extent = scaled ? drawnExtent_ : gameExtent_;
  DrawContext context{*commands_, parts_->upload, Pass::Scene, extent};
  drawAll(frame_->scene, context, extent);
}

void FrameRecorder::drawPost(const rhi::Image& sceneColor) {
  commands_->finishSampledTarget(sceneColor);
  commands_->beginRendering({.extent = extent_,
                             .color = {.view = begun_->view, .clear = frame_->clearColor},
                             .depth = {}});
  DrawContext context{
      *commands_,  parts_->upload, Pass::Post, gameExtent_, parts_->frameTargets.sceneColorId(),
      drawnExtent_};
  commands_->setViewport(fullViewport(gameExtent_));
  commands_->setScissor(fullRect(gameExtent_));
  post_->draw(context);
  commands_->endRendering();
}

void FrameRecorder::drawUi() {
  commands_->colorPassBarrier();
  commands_->beginRendering(
      {.extent = extent_, .color = {.view = begun_->view, .clear = std::nullopt}, .depth = {}});
  DrawContext game{*commands_, parts_->upload, Pass::Ui, gameExtent_};
  drawAll(frame_->ui, game, gameExtent_);
  DrawContext screen{*commands_, parts_->upload, Pass::Ui, extent_};
  drawAll(frame_->screen, screen, extent_);
  if (frame_->overlay) {
    frame_->overlay(*begun_);
  }
  commands_->endRendering();
}

} // namespace dwe::render
