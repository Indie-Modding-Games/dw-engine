#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <RhiBuffer.hpp>
#include <RhiGpuReport.hpp>
#include <RhiImage.hpp>

#include <vk_mem_alloc.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <span>
#include <utility>

#include "VulkanCalls.hpp"
#include "device/DeviceState.hpp"
#include "messages.hpp"

namespace dwe::rhi {
namespace {

VkImageUsageFlags imageUsageFlags(ImageUsage usage, bool mipmapped) {
  VkImageUsageFlags flags = 0;
  if (hasAll(usage, ImageUsage::Sampled)) {
    // Sampled images are filled and updated by copies, and start cleared; a mip chain is blitted
    // from level to level.
    flags |= VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (mipmapped) {
      flags |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }
  }
  if (hasAll(usage, ImageUsage::ColorTarget)) {
    flags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  }
  if (hasAll(usage, ImageUsage::DepthTarget)) {
    flags |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
  }
  return flags;
}

core::Result<void> checkImageExtent(VkPhysicalDevice physicalDevice, Extent extent) {
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(physicalDevice, &properties);
  const std::uint32_t maxSide = properties.limits.maxImageDimension2D;
  if (extent.width == 0 || extent.height == 0 || extent.width > maxSide ||
      extent.height > maxSide) {
    return core::fail(std::format("an image has 1 to {} pixels on a side; this one is {}x{}",
                                  maxSide, extent.width, extent.height));
  }
  return {};
}

void releaseImage(Device*& device, const ImageHandles& handles) {
  if (device == nullptr) {
    return;
  }
  device->destroyLater(
      [gpu = device->nativeHandles().device, allocator = device->state().gpu.allocator, handles] {
        vkDestroyImageView(gpu, handles.view, nullptr);
        vmaDestroyImage(allocator, handles.image, handles.allocation);
      });
  device = nullptr;
}

} // namespace

std::uint32_t mipLevelCount(Extent extent) {
  std::uint32_t levels = 1;
  for (std::uint32_t side = std::max(extent.width, extent.height); side > 1; side /= 2) {
    ++levels;
  }
  return levels;
}

core::Result<void> checkImageWrite(Extent extent, Format format, const Rect& region,
                                   std::size_t pixelBytes) {
  const std::uint32_t texelBytes = bytesPerPixel(format);
  if (texelBytes == 0) {
    return core::fail("only color images can be written from the CPU");
  }
  if (region.x < 0 || region.y < 0 || region.width == 0 || region.height == 0 ||
      std::uint64_t{static_cast<std::uint32_t>(region.x)} + region.width > extent.width ||
      std::uint64_t{static_cast<std::uint32_t>(region.y)} + region.height > extent.height) {
    return core::fail(std::format("the region {}x{} at ({}, {}) is not inside the {}x{} image",
                                  region.width, region.height, region.x, region.y, extent.width,
                                  extent.height));
  }
  if (const std::uint64_t expected = std::uint64_t{region.width} * region.height * texelBytes;
      pixelBytes != expected) {
    return core::fail(std::format("a {}x{} region needs {} bytes, not {}", region.width,
                                  region.height, expected, pixelBytes));
  }
  return {};
}

core::Result<Image> Image::create(Device& device, const ImageDesc& desc) {
  return make(device, desc, 0);
}

core::Result<Image> Image::make(Device& device, const ImageDesc& desc,
                                VkImageUsageFlags extraUsage) {
  const NativeHandles gpu = device.nativeHandles();
  if (auto valid = checkImageExtent(gpu.physicalDevice, desc.extent); !valid) {
    return std::unexpected{valid.error()};
  }
  if (desc.format == Format::Undefined ||
      isDepthFormat(desc.format) != hasAll(desc.usage, ImageUsage::DepthTarget)) {
    return core::fail("depth images, and only they, are depth targets");
  }

  const bool mipmapped =
      desc.mipmapped && hasAll(desc.usage, ImageUsage::Sampled) && !isDepthFormat(desc.format);
  const bool target =
      hasAll(desc.usage, ImageUsage::ColorTarget) || hasAll(desc.usage, ImageUsage::DepthTarget);
  if (desc.samples != 1 && (!target || hasAll(desc.usage, ImageUsage::Sampled) ||
                            (desc.samples != 2 && desc.samples != 4 && desc.samples != 8))) {
    return core::fail("only render targets that are not sampled take 2, 4 or 8 samples per pixel");
  }
  Image image{device, desc.extent, desc.format, mipmapped ? mipLevelCount(desc.extent) : 1};
  const VkImageCreateInfo imageInfo{
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .pNext = nullptr,
      .flags = 0,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = toVulkan(desc.format),
      .extent = {.width = desc.extent.width, .height = desc.extent.height, .depth = 1},
      .mipLevels = image.mipLevels_,
      .arrayLayers = 1,
      .samples = static_cast<VkSampleCountFlagBits>(desc.samples),
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = imageUsageFlags(desc.usage, mipmapped) | extraUsage,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .queueFamilyIndexCount = 0,
      .pQueueFamilyIndices = nullptr,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
  };

  VmaAllocationCreateInfo allocationInfo{};
  allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
  if (target) {
    // Render targets are recreated with the window: give them their own memory, as drivers prefer.
    allocationInfo.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
  }
  if (const VkResult result =
          vmaCreateImage(device.state().gpu.allocator, &imageInfo, &allocationInfo,
                         &image.handles_.image, &image.handles_.allocation, nullptr);
      gpuCheck("vmaCreateImage", result) != VK_SUCCESS) {
    image.device_ = nullptr;
    return core::fail(
        std::format("could not create a {}x{} image", desc.extent.width, desc.extent.height));
  }

  VkImageViewCreateInfo viewInfo{};
  viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  viewInfo.image = image.handles_.image;
  viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
  viewInfo.format = imageInfo.format;
  viewInfo.subresourceRange = {.aspectMask = aspectOf(desc.format),
                               .baseMipLevel = 0,
                               .levelCount = image.mipLevels_,
                               .baseArrayLayer = 0,
                               .layerCount = 1};
  if (gpuCheck("vkCreateImageView", vkCreateImageView(gpu.device, &viewInfo, nullptr,
                                                      &image.handles_.view)) != VK_SUCCESS) {
    return core::fail("could not create the view of an image");
  }

  if (hasAll(desc.usage, ImageUsage::Sampled) && desc.initialize) {
    auto cleared = submitAndWait(device, [&](VkCommandBuffer commands) {
      recordImageClear(device.state().gpu.calls, commands, image.handles_.image);
    });
    if (!cleared) {
      return std::unexpected{cleared.error()};
    }
  }
  return image;
}

core::Result<Image> Image::createTexture(Device& device, Extent extent,
                                         std::span<const std::byte> pixels, bool mipmapped) {
  if (auto valid = checkImageWrite(extent, Format::Rgba8Unorm,
                                   {.x = 0, .y = 0, .width = extent.width, .height = extent.height},
                                   pixels.size());
      !valid) {
    return std::unexpected{valid.error()};
  }
  if (auto valid = checkImageExtent(device.nativeHandles().physicalDevice, extent); !valid) {
    return std::unexpected{valid.error()};
  }
  const VkFormat format = toVulkan(Format::Rgba8Unorm);
  const VkImageUsageFlags usage = imageUsageFlags(ImageUsage::Sampled, false);
  if (const auto host = mipmapped ? std::nullopt : device.state().hostCopies.find(format, usage)) {
    auto image = make(device,
                      {.extent = extent,
                       .format = Format::Rgba8Unorm,
                       .usage = ImageUsage::Sampled,
                       .initialize = false},
                      VK_IMAGE_USAGE_HOST_TRANSFER_BIT);
    if (image) {
      const VkMemoryToImageCopy region{
          .sType = VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY,
          .pNext = nullptr,
          .pHostPointer = pixels.data(),
          .memoryRowLength = 0,
          .memoryImageHeight = 0,
          .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .mipLevel = 0,
                               .baseArrayLayer = 0,
                               .layerCount = 1},
          .imageOffset = {.x = 0, .y = 0, .z = 0},
          .imageExtent = {.width = extent.width, .height = extent.height, .depth = 1},
      };
      if (auto written = hostWriteImage(device.nativeHandles().device, *host, image->handles_.image,
                                        1, std::span{&region, 1});
          !written) {
        return std::unexpected{written.error()};
      }
      return image;
    }
    core::logWarning("{}",
                     core::formatMessage(messages::HostCopyImageFailed, extent.width, extent.height,
                                         image.error().message, static_cast<std::int32_t>(format)));
    device.state().hostCopies.refuse(format, usage);
  }
  auto image = create(device, {.extent = extent,
                               .format = Format::Rgba8Unorm,
                               .usage = ImageUsage::Sampled,
                               .mipmapped = mipmapped});
  if (!image) {
    return image;
  }
  if (auto written =
          image->write({.x = 0, .y = 0, .width = extent.width, .height = extent.height}, pixels);
      !written) {
    return std::unexpected{written.error()};
  }
  return image;
}

core::Result<void> Image::write(const Rect& region, std::span<const std::byte> pixels) {
  DWE_ASSERT(device_ != nullptr);
  if (auto valid = checkImageWrite(extent_, format_, region, pixels.size()); !valid) {
    return valid;
  }
  auto staging = Buffer::create(
      *device_,
      {.size = pixels.size(), .usage = BufferUsage::Storage, .location = MemoryLocation::Host});
  if (!staging) {
    return std::unexpected{staging.error()};
  }
  std::memcpy(staging->mapped().data(), pixels.data(), pixels.size());
  return submitAndWait(*device_, [&](VkCommandBuffer commands) {
    recordImageWrite(device_->state().gpu.calls, commands, handles_.image, staging->native(), 0,
                     region, extent_, mipLevels_);
  });
}

Image::Image(Image&& other) noexcept
    : device_(std::exchange(other.device_, nullptr)), handles_(std::exchange(other.handles_, {})),
      extent_(std::exchange(other.extent_, {})),
      format_(std::exchange(other.format_, Format::Undefined)),
      mipLevels_(std::exchange(other.mipLevels_, 1U)) {}

Image& Image::operator=(Image&& other) noexcept {
  if (this != &other) {
    releaseImage(device_, handles_);
    device_ = std::exchange(other.device_, nullptr);
    handles_ = std::exchange(other.handles_, {});
    extent_ = std::exchange(other.extent_, {});
    format_ = std::exchange(other.format_, Format::Undefined);
    mipLevels_ = std::exchange(other.mipLevels_, 1U);
  }
  return *this;
}

Image::~Image() {
  releaseImage(device_, handles_);
}

Format swapchainFormat(const Device& device) {
  return fromVulkan(device.nativeHandles().swapchainFormat);
}

std::uint32_t maxSampleCount(const Device& device, std::uint32_t wanted) {
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(device.nativeHandles().physicalDevice, &properties);
  const VkSampleCountFlags supported = properties.limits.framebufferColorSampleCounts &
                                       properties.limits.framebufferDepthSampleCounts;
  for (const std::uint32_t samples : {8U, 4U, 2U}) {
    if (samples <= wanted && (supported & samples) != 0) {
      return samples;
    }
  }
  return 1;
}

Format bestDepthFormat(const Device& device) {
  const VkPhysicalDevice physicalDevice = device.nativeHandles().physicalDevice;
  for (const Format format : std::array{Format::Depth32Float, Format::Depth24UnormX8}) {
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice, toVulkan(format), &properties);
    if ((properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0) {
      return format;
    }
  }
  return Format::Depth16Unorm;
}

} // namespace dwe::rhi
