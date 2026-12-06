#include <CoreAssert.hpp>
#include <RhiGpuReport.hpp>
#include <RhiImageCommands.hpp>

#include <format>

#include "VulkanCalls.hpp"
#include "device/Sync2Calls.hpp"

namespace dwe::rhi {

void ImageCommands::colorPassBarrier() {
  VkMemoryBarrier2 barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
  barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
  barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
  barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
  barrier.dstAccessMask =
      VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
  VkDependencyInfo dependency{};
  dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
  dependency.memoryBarrierCount = 1;
  dependency.pMemoryBarriers = &barrier;
  calls_->pipelineBarrier2(commands_, &dependency);
}

void ImageCommands::prepareColorTarget(const Image& color) {
  transitionImage(
      *calls_, commands_, color.native(), VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
      VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
      VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

void ImageCommands::prepareDepthTarget(const Image& depth) {
  constexpr VkPipelineStageFlags2 DepthStages =
      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
  transitionImage(*calls_, commands_, depth.native(), VK_IMAGE_ASPECT_DEPTH_BIT,
                  VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, DepthStages,
                  VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, DepthStages,
                  VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
}

void ImageCommands::initializeImage(const Image& image) {
  DWE_ASSERT(bytesPerPixel(image.format()) != 0);
  recordImageClear(*calls_, commands_, image.native());
}

void ImageCommands::prepareSampledTarget(const Image& color) {
  transitionImage(*calls_, commands_, color.native(), VK_IMAGE_ASPECT_COLOR_BIT,
                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                  VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
}

void ImageCommands::finishSampledTarget(const Image& color) {
  transitionImage(
      *calls_, commands_, color.native(), VK_IMAGE_ASPECT_COLOR_BIT,
      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
      VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}

void ImageCommands::writeImage(const Image& image, const Rect& region,
                               const UploadAllocation& source) {
  DWE_ASSERT(source.buffer != nullptr);
  DWE_ASSERT(
      checkImageWrite(image.extent(), image.format(), region, source.data.size()).has_value());
  gpuNoteActivity(std::format("image write: {}x{} into {}x{} with {} mips", region.width,
                              region.height, image.extent().width, image.extent().height,
                              image.mipLevels()));
  recordImageWrite(*calls_, commands_, image.native(), source.buffer->native(), source.offset,
                   region, image.extent(), image.mipLevels());
  gpuMarker(commands_, GpuWork::Frame);
}

} // namespace dwe::rhi
