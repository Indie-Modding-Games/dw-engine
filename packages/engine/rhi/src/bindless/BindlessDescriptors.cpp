#include "bindless/BindlessDescriptors.hpp"

#include <RhiGpuReport.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace dwe::rhi {
namespace {

constexpr std::uint32_t TextureBinding = 0;
constexpr std::uint32_t SamplerBinding = 1;

// Anisotropy of the linear samplers, clamped to the GPU's limit.
constexpr float MaxAnisotropy = 16.0F;
// Above any mip level a texture has: anisotropic sampling with VK_LOD_CLAMP_NONE faults on some
// RDNA drivers.
constexpr float MaxAnisotropicLod = 24.0F;

struct SamplerSettings {
  VkFilter filter;
  VkSamplerAddressMode address;
};

// In the order of SamplerKind. Nearest samplers keep texels sharp (pixel art, UI) and pick the
// nearest mip level; linear ones blend between mip levels and filter anisotropically.
constexpr std::array<SamplerSettings, SamplerKindCount> SamplerTable{{
    {.filter = VK_FILTER_NEAREST, .address = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE},
    {.filter = VK_FILTER_NEAREST, .address = VK_SAMPLER_ADDRESS_MODE_REPEAT},
    {.filter = VK_FILTER_LINEAR, .address = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE},
    {.filter = VK_FILTER_LINEAR, .address = VK_SAMPLER_ADDRESS_MODE_REPEAT},
}};

VkSamplerCreateInfo samplerInfo(const SamplerSettings& settings, float maxAnisotropy) {
  VkSamplerCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
  info.magFilter = settings.filter;
  info.minFilter = settings.filter;
  const bool linear = settings.filter == VK_FILTER_LINEAR;
  info.mipmapMode = linear ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
  info.anisotropyEnable = linear ? VK_TRUE : VK_FALSE;
  info.maxAnisotropy = std::min(MaxAnisotropy, maxAnisotropy);
  info.addressModeU = settings.address;
  info.addressModeV = settings.address;
  info.addressModeW = settings.address;
  info.maxLod = linear ? MaxAnisotropicLod : VK_LOD_CLAMP_NONE;
  return info;
}

core::Result<void> createSamplers(VkDevice device, float maxAnisotropy,
                                  std::array<VkSampler, SamplerKindCount>& samplers) {
  for (std::size_t kind = 0; kind < SamplerKindCount; ++kind) {
    const VkSamplerCreateInfo info = samplerInfo(SamplerTable[kind], maxAnisotropy);
    if (gpuCheck("vkCreateSampler", vkCreateSampler(device, &info, nullptr, &samplers[kind])) !=
        VK_SUCCESS) {
      return core::fail("could not create the samplers of the bindless table");
    }
  }
  return {};
}

core::Result<void> createPipelineLayout(VkDevice device, const VkDescriptorSetLayout& setLayout,
                                        VkPipelineLayout& pipelineLayout) {
  const VkPushConstantRange pushConstants{
      .stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS, .offset = 0, .size = PushConstantBytes};
  const VkPipelineLayoutCreateInfo info{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                        .pNext = nullptr,
                                        .flags = 0,
                                        .setLayoutCount = 1,
                                        .pSetLayouts = &setLayout,
                                        .pushConstantRangeCount = 1,
                                        .pPushConstantRanges = &pushConstants};
  if (gpuCheck("vkCreatePipelineLayout",
               vkCreatePipelineLayout(device, &info, nullptr, &pipelineLayout)) != VK_SUCCESS) {
    return core::fail("could not create the pipeline layout of the bindless table");
  }
  return {};
}

} // namespace

void writeBindlessView(VkDevice device, VkDescriptorSet set, std::uint32_t slot, VkImageView view) {
  const VkDescriptorImageInfo imageInfo{.sampler = VK_NULL_HANDLE,
                                        .imageView = view,
                                        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  VkWriteDescriptorSet descriptor{};
  descriptor.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
  descriptor.dstSet = set;
  descriptor.dstBinding = TextureBinding;
  descriptor.dstArrayElement = slot;
  descriptor.descriptorCount = 1;
  descriptor.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
  descriptor.pImageInfo = &imageInfo;
  vkUpdateDescriptorSets(device, 1, &descriptor, 0, nullptr);
}

core::Result<std::unique_ptr<BindlessDescriptors>>
BindlessDescriptors::create(Device& device, std::uint32_t capacity, float maxAnisotropy) {
  std::unique_ptr<BindlessDescriptors> made{new BindlessDescriptors{device}};
  const VkDevice gpu = device.nativeHandles().device;
  core::Result<void> created = createSamplers(gpu, maxAnisotropy, made->samplers_);
  if (created) {
    created = made->createSetLayout(capacity);
  }
  if (created) {
    created = made->createSet(capacity);
  }
  if (created) {
    created = made->createFallback(capacity);
  }
  if (created) {
    created = createPipelineLayout(gpu, made->setLayout_, made->pipelineLayout_);
  }
  if (!created) {
    return std::unexpected{created.error()};
  }
  return made;
}

BindlessDescriptors::~BindlessDescriptors() {
  // Frames in flight may still use the set and the layout: they go when those frames finish.
  device_->destroyLater([device = device_->nativeHandles().device, pipelineLayout = pipelineLayout_,
                         pool = pool_, setLayout = setLayout_, samplers = samplers_] {
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
    vkDestroyDescriptorPool(device, pool, nullptr);
    vkDestroyDescriptorSetLayout(device, setLayout, nullptr);
    for (VkSampler sampler : samplers) {
      vkDestroySampler(device, sampler, nullptr);
    }
  });
}

void BindlessDescriptors::write(std::uint32_t slot, VkImageView view) const {
  writeBindlessView(device_->nativeHandles().device, set_, slot, view);
}

core::Result<void> BindlessDescriptors::createSetLayout(std::uint32_t capacity) {
  const std::array bindings{
      VkDescriptorSetLayoutBinding{.binding = TextureBinding,
                                   .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                   .descriptorCount = capacity,
                                   .stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS,
                                   .pImmutableSamplers = nullptr},
      VkDescriptorSetLayoutBinding{.binding = SamplerBinding,
                                   .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,
                                   .descriptorCount = SamplerKindCount,
                                   .stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS,
                                   .pImmutableSamplers = samplers_.data()},
  };
  // Textures come and go while frames that use the set are in flight, and shaders only touch the
  // registered ones: a slot is written only while no pending frame uses it (remove() defers its
  // reset and reuse).
  const std::array<VkDescriptorBindingFlags, 2> bindingFlags{
      VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT |
          VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT |
          VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT,
      0};
  const VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
      .pNext = nullptr,
      .bindingCount = static_cast<std::uint32_t>(bindingFlags.size()),
      .pBindingFlags = bindingFlags.data()};
  const VkDescriptorSetLayoutCreateInfo layoutInfo{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .pNext = &flagsInfo,
      .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
      .bindingCount = static_cast<std::uint32_t>(bindings.size()),
      .pBindings = bindings.data()};
  if (gpuCheck("vkCreateDescriptorSetLayout",
               vkCreateDescriptorSetLayout(device_->nativeHandles().device, &layoutInfo, nullptr,
                                           &setLayout_)) != VK_SUCCESS) {
    return core::fail("could not create the layout of the bindless table");
  }
  return {};
}

core::Result<void> BindlessDescriptors::createSet(std::uint32_t capacity) {
  const VkDevice device = device_->nativeHandles().device;
  const std::array poolSizes{
      VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = capacity},
      VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_SAMPLER, .descriptorCount = SamplerKindCount},
  };
  const VkDescriptorPoolCreateInfo poolInfo{
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .pNext = nullptr,
      .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
      .maxSets = 1,
      .poolSizeCount = static_cast<std::uint32_t>(poolSizes.size()),
      .pPoolSizes = poolSizes.data()};
  if (gpuCheck("vkCreateDescriptorPool",
               vkCreateDescriptorPool(device, &poolInfo, nullptr, &pool_)) != VK_SUCCESS) {
    return core::fail("could not create the pool of the bindless table");
  }
  const VkDescriptorSetAllocateInfo setInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                            .pNext = nullptr,
                                            .descriptorPool = pool_,
                                            .descriptorSetCount = 1,
                                            .pSetLayouts = &setLayout_};
  if (gpuCheck("vkAllocateDescriptorSets", vkAllocateDescriptorSets(device, &setInfo, &set_)) !=
      VK_SUCCESS) {
    return core::fail("could not allocate the bindless table");
  }
  return {};
}

core::Result<void> BindlessDescriptors::createFallback(std::uint32_t capacity) {
  // A stale id then samples a live white texel, not a destroyed image.
  constexpr std::array WhiteTexel{std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}};
  auto fallback = Image::createTexture(*device_, {.width = 1, .height = 1}, WhiteTexel);
  if (!fallback) {
    return std::unexpected{fallback.error()};
  }
  fallback_.emplace(std::move(*fallback));
  for (std::uint32_t slot = 0; slot < capacity; ++slot) {
    write(slot, fallback_->view());
  }
  return {};
}

} // namespace dwe::rhi
