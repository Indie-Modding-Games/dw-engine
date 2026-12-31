#include <CoreLog.hpp>
#include <RenderCamera.hpp>
#include <RenderScreenTarget.hpp>
#include <SceneTextures.hpp>

#include <renderer/MultisampledImages.hpp>
#include <renderer/TextureStore.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace dwe::render {

namespace {

// A scene target's own depth, and its color, which the frame's later passes sample.
core::Result<rhi::Image> sceneTargetDepth(rhi::Device& device, rhi::Extent extent,
                                          rhi::Format format) {
  return rhi::Image::create(
      device, {.extent = extent, .format = format, .usage = rhi::ImageUsage::DepthTarget});
}

core::Result<rhi::Image> sceneTargetColor(rhi::Device& device, rhi::Extent extent,
                                          rhi::Format format) {
  return rhi::Image::create(device,
                            {.extent = extent,
                             .format = format,
                             .usage = rhi::ImageUsage::Sampled | rhi::ImageUsage::ColorTarget});
}

} // namespace

core::Result<rhi::TextureId> SceneTextures::create(rhi::Extent extent) {
  return add(extent, std::nullopt);
}

core::Result<rhi::TextureId> SceneTextures::createScreen(rhi::Extent shape) {
  // Drawn at the shape's size until the first frame says the window's.
  return add(shape, shape);
}

core::Result<rhi::TextureId> SceneTextures::add(rhi::Extent extent,
                                                std::optional<rhi::Extent> shape) {
  auto depth = sceneTargetDepth(*device_, extent, formats_.depth);
  if (!depth)
    return std::unexpected{depth.error()};
  auto color = sceneTargetColor(*device_, extent, formats_.color);
  if (!color)
    return std::unexpected{color.error()};
  auto texture = store_->add(std::move(*color));
  if (!texture)
    return std::unexpected{texture.error()};
  targets_.push_back({.color = *texture,
                      .depth = std::move(*depth),
                      .shape = shape,
                      .msaaColor = std::nullopt,
                      .msaaDepth = std::nullopt});
  return *texture;
}

void SceneTextures::resize(rhi::TextureId texture, rhi::Extent extent) {
  const auto target = std::ranges::find(targets_, texture, &Target::color);
  const rhi::Image* image = store_->find(texture);
  if (target == targets_.end() || image == nullptr || image->extent() == extent) {
    return;
  }
  bool idle = false;
  remake(*target, extent, idle);
}

void SceneTextures::fit(rhi::Extent window) {
  bool idle = false;
  for (Target& target : targets_) {
    const rhi::Image* image = store_->find(target.color);
    if (!target.shape || image == nullptr)
      continue;
    const rhi::Extent wanted = screenTargetExtent(*target.shape, window);
    if (image->extent() == wanted || !remake(target, wanted, idle))
      continue;
    core::logDebug("renderer: screen target {} drawn at {}x{} for a {}x{} window",
                   target.color.index, wanted.width, wanted.height, window.width, window.height);
  }
}

bool SceneTextures::remake(Target& target, rhi::Extent wanted, bool& idle) {
  auto depth = sceneTargetDepth(*device_, wanted, formats_.depth);
  auto color = sceneTargetColor(*device_, wanted, formats_.color);
  if (!depth || !color) {
    core::logWarning("renderer: cannot remake a {}x{} screen target ({}); it keeps its size",
                     wanted.width, wanted.height,
                     !depth ? depth.error().message : color.error().message);
    target.shape.reset();
    return false;
  }
  // The id stays (the UI holds it), so no frame in flight may still sample the old image.
  if (!idle) {
    device_->waitIdle();
    idle = true;
  }
  store_->replace(target.color, std::move(*color));
  target.depth = std::move(*depth);
  target.msaaColor.reset();
  target.msaaDepth.reset();
  return true;
}

bool SceneTextures::multisampled(Target& target, rhi::Extent extent, bool multisampling) {
  if (!multisampling) {
    target.msaaColor.reset();
    target.msaaDepth.reset();
    return false;
  }
  if (target.msaaColor && target.msaaDepth && target.msaaColor->extent() == extent)
    return true;
  target.msaaColor.reset();
  target.msaaDepth.reset();
  auto images = makeMultisampled(*device_, extent, formats_);
  if (!images) {
    core::logWarning("renderer: cannot make a {}x{} multisampled scene target ({}); drawing it "
                     "without antialiasing",
                     extent.width, extent.height, images.error().message);
    return false;
  }
  target.msaaColor = std::move(images->color);
  target.msaaDepth = std::move(images->depth);
  return true;
}

const rhi::Image* SceneTextures::colorOf(rhi::TextureId texture) const {
  if (std::ranges::find(targets_, texture, &Target::color) == targets_.end()) {
    return nullptr;
  }
  return store_->find(texture);
}

void SceneTextures::prepare(rhi::UploadRing& upload, const TextureScene& scene) const {
  const rhi::Image* color = colorOf(scene.target);
  if (color == nullptr)
    return;
  PrepareContext context{upload, color->extent()};
  for (Drawer* drawer : scene.drawers)
    drawer->prepare(context);
}

void SceneTextures::draw(rhi::CommandList& commands, rhi::UploadRing& upload,
                         const TextureScene& scene, bool multisampling) {
  const auto target = std::ranges::find(targets_, scene.target, &Target::color);
  const rhi::Image* color = store_->find(scene.target);
  if (target == targets_.end() || color == nullptr)
    return;
  const rhi::Extent size = color->extent();
  // A target drawn over keeps its pixels, which multisampled targets do not: it stays single.
  const bool msaa = !scene.keep && multisampled(*target, size, multisampling);
  const rhi::Image& depth = msaa ? *target->msaaDepth : target->depth;
  commands.prepareSampledTarget(*color);
  commands.prepareDepthTarget(depth);
  if (msaa)
    commands.prepareColorTarget(*target->msaaColor);
  const std::optional<std::array<float, 4>> clear =
      scene.keep ? std::nullopt : std::optional{std::array{0.F, 0.F, 0.F, 0.F}};
  commands.beginRendering({.extent = size,
                           .color = {.view = msaa ? target->msaaColor->view() : color->view(),
                                     .clear = clear,
                                     .resolve = msaa ? color->view() : VK_NULL_HANDLE},
                           .depth = {.view = depth.view(), .clear = 1.F},
                           .samples = msaa ? formats_.samples : 1U});
  DrawContext context{commands, upload, Pass::Scene, size};
  for (Drawer* drawer : scene.drawers) {
    commands.setViewport(fullViewport(size));
    commands.setScissor(fullRect(size));
    drawer->draw(context);
  }
  commands.endRendering();
  commands.finishSampledTarget(*color);
}

void SceneTextures::forget(rhi::TextureId texture) {
  std::erase_if(targets_, [texture](const Target& target) { return target.color == texture; });
}

} // namespace dwe::render
