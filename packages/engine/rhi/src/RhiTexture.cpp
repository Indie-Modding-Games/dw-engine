#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <RhiGpuReport.hpp>
#include <RhiTexture.hpp>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "VulkanCalls.hpp"
#include "device/DeviceState.hpp"
#include "messages.hpp"

namespace dwe::rhi {
namespace {

constexpr VkDeviceSize BytesPerTexel = 4;
constexpr std::uint32_t BlockSide = 4;
constexpr VkDeviceSize BytesPerBlock = 16;

VkFormat vulkanFormat(TextureFormat format) {
  switch (format) {
  case TextureFormat::Rgba8Unorm:
    return VK_FORMAT_R8G8B8A8_UNORM;
  case TextureFormat::Rgba8Srgb:
    return VK_FORMAT_R8G8B8A8_SRGB;
  case TextureFormat::Bc7Unorm:
    return VK_FORMAT_BC7_UNORM_BLOCK;
  case TextureFormat::Bc7Srgb:
    return VK_FORMAT_BC7_SRGB_BLOCK;
  }
  return VK_FORMAT_UNDEFINED;
}

bool isBc7(TextureFormat format) {
  return format == TextureFormat::Bc7Unorm || format == TextureFormat::Bc7Srgb;
}

VkDeviceSize levelBytes(TextureFormat format, VkExtent3D extent) {
  if (isBc7(format)) {
    return VkDeviceSize{(extent.width + BlockSide - 1) / BlockSide} *
           ((extent.height + BlockSide - 1) / BlockSide) * BytesPerBlock;
  }
  return VkDeviceSize{extent.width} * extent.height * BytesPerTexel;
}

VkExtent3D levelExtent(std::uint32_t width, std::uint32_t height, std::uint32_t level) {
  return {
      .width = std::max(width >> level, 1U), .height = std::max(height >> level, 1U), .depth = 1};
}

// One copy region per mip level of desc, each made by make from the level, its color layers and
// its size.
template <typename Region, typename Make>
std::vector<Region> levelRegions(const TextureDesc& desc, const Make& make) {
  std::vector<Region> regions;
  regions.reserve(desc.levels.size());
  for (std::uint32_t level = 0; level < desc.levels.size(); ++level) {
    regions.push_back(make(level,
                           VkImageSubresourceLayers{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                                    .mipLevel = level,
                                                    .baseArrayLayer = 0,
                                                    .layerCount = 1},
                           levelExtent(desc.width, desc.height, level)));
  }
  return regions;
}

std::optional<std::uint32_t> findMemoryType(VkPhysicalDevice physicalDevice,
                                            std::uint32_t allowedTypes,
                                            VkMemoryPropertyFlags properties) {
  VkPhysicalDeviceMemoryProperties memory{};
  vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memory);
  for (std::uint32_t type = 0; type < memory.memoryTypeCount; ++type) {
    if ((allowedTypes & (1U << type)) != 0 &&
        (memory.memoryTypes[type].propertyFlags & properties) == properties) {
      return type;
    }
  }
  return std::nullopt;
}

core::Result<VkDeviceMemory> allocate(const NativeHandles& gpu,
                                      const VkMemoryRequirements& requirements,
                                      VkMemoryPropertyFlags properties) {
  const auto type = findMemoryType(gpu.physicalDevice, requirements.memoryTypeBits, properties);
  if (!type) {
    return core::fail("the GPU has no memory type for textures");
  }
  const VkMemoryAllocateInfo info{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                  .pNext = nullptr,
                                  .allocationSize = requirements.size,
                                  .memoryTypeIndex = *type};
  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (gpuCheck("vkAllocateMemory", vkAllocateMemory(gpu.device, &info, nullptr, &memory)) !=
      VK_SUCCESS) {
    return core::fail(std::format("could not allocate {} bytes of GPU memory", requirements.size));
  }
  return memory;
}

struct ImageMemory {
  VkImage image;
  VkDeviceMemory memory;
};

// An image bound to its own device-local memory; nothing is left behind when a step fails.
core::Result<ImageMemory> createImageMemory(const NativeHandles& gpu,
                                            const VkImageCreateInfo& info) {
  VkImage image = VK_NULL_HANDLE;
  if (gpuCheck("vkCreateImage", vkCreateImage(gpu.device, &info, nullptr, &image)) != VK_SUCCESS) {
    return core::fail(
        std::format("could not create a {}x{} texture", info.extent.width, info.extent.height));
  }
  VkMemoryRequirements requirements{};
  vkGetImageMemoryRequirements(gpu.device, image, &requirements);
  auto memory = allocate(gpu, requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  if (!memory) {
    vkDestroyImage(gpu.device, image, nullptr);
    return std::unexpected{memory.error()};
  }
  if (gpuCheck("vkBindImageMemory", vkBindImageMemory(gpu.device, image, *memory, 0)) !=
      VK_SUCCESS) {
    vkDestroyImage(gpu.device, image, nullptr);
    vkFreeMemory(gpu.device, *memory, nullptr);
    return core::fail("could not bind the memory of a texture");
  }
  return ImageMemory{.image = image, .memory = *memory};
}

// The staging buffer and the one-off commands of an upload, destroyed when it ends.
struct Upload {
  VkDevice device = VK_NULL_HANDLE;
  VkBuffer buffer = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkCommandPool pool = VK_NULL_HANDLE;
  VkFence fence = VK_NULL_HANDLE;

  Upload() = default;
  Upload(const Upload&) = delete;
  Upload& operator=(const Upload&) = delete;
  Upload(Upload&&) = delete;
  Upload& operator=(Upload&&) = delete;
  ~Upload() {
    vkDestroyFence(device, fence, nullptr);
    vkDestroyCommandPool(device, pool, nullptr);
    vkDestroyBuffer(device, buffer, nullptr);
    vkFreeMemory(device, memory, nullptr);
  }
};

// Where each level starts in the staging buffer: copies from a buffer start at multiples of the
// texel block size.
std::vector<VkDeviceSize> levelOffsets(std::span<const std::span<const std::byte>> levels) {
  std::vector<VkDeviceSize> offsets;
  VkDeviceSize offset = 0;
  for (const auto level : levels) {
    offsets.push_back(offset);
    offset += (level.size() + BytesPerBlock - 1) / BytesPerBlock * BytesPerBlock;
  }
  offsets.push_back(offset);
  return offsets;
}

core::Result<void> fill(Upload& upload, const NativeHandles& gpu,
                        std::span<const std::span<const std::byte>> levels,
                        std::span<const VkDeviceSize> offsets) {
  VkBufferCreateInfo bufferInfo{};
  bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bufferInfo.size = offsets.back();
  bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  if (gpuCheck("vkCreateBuffer (staging)",
               vkCreateBuffer(gpu.device, &bufferInfo, nullptr, &upload.buffer)) != VK_SUCCESS) {
    return core::fail("could not create the staging buffer of a texture");
  }
  VkMemoryRequirements requirements{};
  vkGetBufferMemoryRequirements(gpu.device, upload.buffer, &requirements);
  auto memory =
      allocate(gpu, requirements,
               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  if (!memory) {
    return std::unexpected{memory.error()};
  }
  upload.memory = *memory;
  vkBindBufferMemory(gpu.device, upload.buffer, upload.memory, 0);

  void* mapped = nullptr;
  if (gpuCheck("vkMapMemory (staging)", vkMapMemory(gpu.device, upload.memory, 0, VK_WHOLE_SIZE, 0,
                                                    &mapped)) != VK_SUCCESS) {
    return core::fail("could not map the staging buffer of a texture");
  }
  for (std::size_t level = 0; level < levels.size(); ++level) {
    std::memcpy(static_cast<std::byte*>(mapped) + offsets[level], levels[level].data(),
                levels[level].size());
  }
  vkUnmapMemory(gpu.device, upload.memory);
  return {};
}

core::Result<void> copyToImage(const NativeHandles& gpu, const Sync2Calls& calls,
                               const TextureDesc& desc, VkImage image) {
  const auto offsets = levelOffsets(desc.levels);
  Upload upload;
  upload.device = gpu.device;
  if (auto filled = fill(upload, gpu, desc.levels, offsets); !filled) {
    return filled;
  }

  VkCommandPoolCreateInfo poolInfo{};
  poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
  poolInfo.queueFamilyIndex = gpu.queueFamily;
  if (vkCreateCommandPool(gpu.device, &poolInfo, nullptr, &upload.pool) != VK_SUCCESS) {
    return core::fail("could not create the command pool of a texture upload");
  }
  VkCommandBufferAllocateInfo allocateInfo{};
  allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocateInfo.commandPool = upload.pool;
  allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocateInfo.commandBufferCount = 1;
  VkCommandBuffer commands = VK_NULL_HANDLE;
  if (vkAllocateCommandBuffers(gpu.device, &allocateInfo, &commands) != VK_SUCCESS) {
    return core::fail("could not allocate the commands of a texture upload");
  }

  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  vkBeginCommandBuffer(commands, &beginInfo);
  transitionImage(calls, commands, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE,
                  VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
  const auto regions = levelRegions<VkBufferImageCopy>(
      desc, [&](std::uint32_t level, VkImageSubresourceLayers layers, VkExtent3D extent) {
        return VkBufferImageCopy{.bufferOffset = offsets[level],
                                 .bufferRowLength = 0,
                                 .bufferImageHeight = 0,
                                 .imageSubresource = layers,
                                 .imageOffset = {.x = 0, .y = 0, .z = 0},
                                 .imageExtent = extent};
      });
  vkCmdCopyBufferToImage(commands, upload.buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                         static_cast<std::uint32_t>(regions.size()), regions.data());
  // Later submissions come after this barrier in submission order, so the frames that sample the
  // image see the copy.
  transitionImage(calls, commands, image, VK_IMAGE_ASPECT_COLOR_BIT,
                  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
  vkEndCommandBuffer(commands);

  const VkFenceCreateInfo fenceInfo{
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .pNext = nullptr, .flags = 0};
  if (vkCreateFence(gpu.device, &fenceInfo, nullptr, &upload.fence) != VK_SUCCESS) {
    return core::fail("could not create the fence of a texture upload");
  }
  VkCommandBufferSubmitInfo commandInfo{};
  commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
  commandInfo.commandBuffer = commands;
  VkSubmitInfo2 submit{};
  submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
  submit.commandBufferInfoCount = 1;
  submit.pCommandBufferInfos = &commandInfo;
  if (calls.queueSubmit2(gpu.queue, 1, &submit, upload.fence) != VK_SUCCESS ||
      vkWaitForFences(gpu.device, 1, &upload.fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
    return core::fail("could not upload a texture to the GPU");
  }
  return {};
}

core::Result<void> hostCopyToImage(const NativeHandles& gpu, const HostImageCopy& host,
                                   const TextureDesc& desc, VkImage image) {
  const auto regions = levelRegions<VkMemoryToImageCopy>(
      desc, [&](std::uint32_t level, VkImageSubresourceLayers layers, VkExtent3D extent) {
        return VkMemoryToImageCopy{.sType = VK_STRUCTURE_TYPE_MEMORY_TO_IMAGE_COPY,
                                   .pNext = nullptr,
                                   .pHostPointer = desc.levels[level].data(),
                                   .memoryRowLength = 0,
                                   .memoryImageHeight = 0,
                                   .imageSubresource = layers,
                                   .imageOffset = {.x = 0, .y = 0, .z = 0},
                                   .imageExtent = extent};
      });
  return hostWriteImage(gpu.device, host, image, static_cast<std::uint32_t>(regions.size()),
                        regions);
}

// The size, the mip levels and their bytes the GPU can take.
core::Result<void> checkDesc(const Device& device, const TextureDesc& desc) {
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(device.nativeHandles().physicalDevice, &properties);
  const std::uint32_t maxSide = properties.limits.maxImageDimension2D;
  if (desc.width == 0 || desc.height == 0 || desc.width > maxSide || desc.height > maxSide) {
    return core::fail(std::format("a texture has 1 to {} pixels on a side; this one is {}x{}",
                                  maxSide, desc.width, desc.height));
  }
  const auto maxLevels =
      static_cast<std::size_t>(std::bit_width(std::max(desc.width, desc.height)));
  if (desc.levels.empty() || desc.levels.size() > maxLevels) {
    return core::fail(std::format("a {}x{} texture has 1 to {} mip levels, not {}", desc.width,
                                  desc.height, maxLevels, desc.levels.size()));
  }
  if (isBc7(desc.format) && !supportsBc7(device)) {
    return core::fail("the GPU does not sample BC7 textures; transcode them to RGBA8 instead");
  }
  for (std::uint32_t level = 0; level < desc.levels.size(); ++level) {
    const VkExtent3D extent = levelExtent(desc.width, desc.height, level);
    if (const VkDeviceSize expected = levelBytes(desc.format, extent);
        desc.levels[level].size() != expected) {
      return core::fail(std::format("mip level {} of a texture is {}x{} and needs {} bytes, not {}",
                                    level, extent.width, extent.height, expected,
                                    desc.levels[level].size()));
    }
  }
  return {};
}

core::Result<void> createView(VkDevice device, const TextureDesc& desc, VkImage image,
                              VkImageView& view) {
  VkImageViewCreateInfo viewInfo{};
  viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  viewInfo.image = image;
  viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
  viewInfo.format = vulkanFormat(desc.format);
  viewInfo.subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = static_cast<std::uint32_t>(desc.levels.size()),
                               .baseArrayLayer = 0,
                               .layerCount = 1};
  if (vkCreateImageView(device, &viewInfo, nullptr, &view) != VK_SUCCESS) {
    return core::fail("could not create the view of a texture");
  }
  return {};
}

} // namespace

core::Result<Texture> Texture::create(Device& device, const TextureDesc& desc) {
  if (auto valid = checkDesc(device, desc); !valid) {
    return std::unexpected{valid.error()};
  }
  const NativeHandles gpu = device.nativeHandles();
  // Whatever this holds goes back to the device if a later step fails.
  Texture texture{device, desc.width, desc.height};
  const VkFormat format = vulkanFormat(desc.format);
  const auto levelCount = static_cast<std::uint32_t>(desc.levels.size());
  HostImageCopies& hostCopies = device.state().hostCopies;
  auto host = hostCopies.find(format, VK_IMAGE_USAGE_SAMPLED_BIT);
  VkImageCreateInfo imageInfo{
      .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .pNext = nullptr,
      .flags = 0,
      .imageType = VK_IMAGE_TYPE_2D,
      .format = format,
      .extent = levelExtent(desc.width, desc.height, 0),
      .mipLevels = levelCount,
      .arrayLayers = 1,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .tiling = VK_IMAGE_TILING_OPTIMAL,
      .usage = VK_IMAGE_USAGE_SAMPLED_BIT |
               static_cast<VkImageUsageFlags>(host ? VK_IMAGE_USAGE_HOST_TRANSFER_BIT
                                                   : VK_IMAGE_USAGE_TRANSFER_DST_BIT),
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .queueFamilyIndexCount = 0,
      .pQueueFamilyIndices = nullptr,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
  auto made = createImageMemory(gpu, imageInfo);
  if (!made && host) {
    core::logWarning("{}",
                     core::formatMessage(messages::HostCopyImageFailed, desc.width, desc.height,
                                         made.error().message, static_cast<std::int32_t>(format)));
    hostCopies.refuse(format, VK_IMAGE_USAGE_SAMPLED_BIT);
    host.reset();
    imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    made = createImageMemory(gpu, imageInfo);
  }
  if (!made) {
    return std::unexpected{made.error()};
  }
  texture.image_ = made->image;
  texture.memory_ = made->memory;

  if (auto copied = host ? hostCopyToImage(gpu, *host, desc, texture.image_)
                         : copyToImage(gpu, device.state().gpu.calls, desc, texture.image_);
      !copied) {
    return std::unexpected{copied.error()};
  }

  if (auto viewed = createView(gpu.device, desc, texture.image_, texture.view_); !viewed) {
    return std::unexpected{viewed.error()};
  }
  return texture;
}

Texture::Texture(Texture&& other) noexcept
    : device_(std::exchange(other.device_, nullptr)),
      image_(std::exchange(other.image_, VK_NULL_HANDLE)),
      memory_(std::exchange(other.memory_, VK_NULL_HANDLE)),
      view_(std::exchange(other.view_, VK_NULL_HANDLE)), width_(std::exchange(other.width_, 0)),
      height_(std::exchange(other.height_, 0)) {}

Texture& Texture::operator=(Texture&& other) noexcept {
  if (this != &other) {
    release();
    device_ = std::exchange(other.device_, nullptr);
    image_ = std::exchange(other.image_, VK_NULL_HANDLE);
    memory_ = std::exchange(other.memory_, VK_NULL_HANDLE);
    view_ = std::exchange(other.view_, VK_NULL_HANDLE);
    width_ = std::exchange(other.width_, 0);
    height_ = std::exchange(other.height_, 0);
  }
  return *this;
}

Texture::~Texture() {
  release();
}

void Texture::release() {
  if (device_ == nullptr) {
    return;
  }
  device_->destroyLater(
      [device = device_->nativeHandles().device, image = image_, memory = memory_, view = view_] {
        vkDestroyImageView(device, view, nullptr);
        vkDestroyImage(device, image, nullptr);
        vkFreeMemory(device, memory, nullptr);
      });
  device_ = nullptr;
}

} // namespace dwe::rhi
