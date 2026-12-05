#include <CoreLog.hpp>

#include <renderer/FrameTargets.hpp>
#include <renderer/MultisampledImages.hpp>

#include <utility>

namespace dwe::render {

const rhi::Image* FrameTargets::depth(rhi::Extent extent) {
  if (depth_ && depth_->extent() == extent) {
    return &*depth_;
  }
  depth_.reset();
  auto depth = rhi::Image::create(
      *device_,
      {.extent = extent, .format = formats_.depth, .usage = rhi::ImageUsage::DepthTarget});
  if (!depth) {
    core::logError("{}", depth.error().message);
    return nullptr;
  }
  depth_ = std::move(*depth);
  return &*depth_;
}

bool FrameTargets::multisampled(rhi::Extent extent) {
  if (msaaColor_ && msaaDepth_ && msaaColor_->extent() == extent) {
    return true;
  }
  msaaColor_.reset();
  msaaDepth_.reset();
  auto images = makeMultisampled(*device_, extent, formats_);
  if (!images) {
    core::logError("renderer: cannot make the {}x{} multisampled targets ({}); drawing without "
                   "antialiasing",
                   extent.width, extent.height, images.error().message);
    return false;
  }
  msaaColor_ = std::move(images->color);
  msaaDepth_ = std::move(images->depth);
  return true;
}

const rhi::Image* FrameTargets::sceneColor(rhi::Extent extent) {
  if (sceneColor_) {
    const rhi::Image* image = store_->find(*sceneColor_);
    if (image != nullptr && image->extent() == extent) {
      return image;
    }
    const rhi::TextureId old = *std::exchange(sceneColor_, std::nullopt);
    if (image != nullptr) {
      uploads_->forget(old);
      store_->remove(old);
    }
  }
  auto color = rhi::Image::create(
      *device_, {.extent = extent,
                 .format = formats_.color,
                 .usage = rhi::ImageUsage::Sampled | rhi::ImageUsage::ColorTarget});
  if (!color) {
    core::logError("{}", color.error().message);
    return nullptr;
  }
  auto texture = store_->add(std::move(*color));
  if (!texture) {
    core::logError("{}", texture.error().message);
    return nullptr;
  }
  sceneColor_ = *texture;
  return store_->find(*texture);
}

void FrameTargets::forget(rhi::TextureId texture) {
  if (sceneColor_ == texture) {
    sceneColor_.reset();
  }
}

} // namespace dwe::render
