#include <CoreLog.hpp>
#include <RhiBindless.hpp>

#include <algorithm>
#include <format>
#include <utility>

#include "bindless/BindlessDescriptors.hpp"

namespace dwe::rhi {
namespace {

// The most textures the GPU lets a set hold and every stage sample, and its anisotropy limit.
struct BindlessLimits {
  std::uint32_t textures;
  float maxAnisotropy;
};

BindlessLimits bindlessLimits(VkPhysicalDevice physicalDevice) {
  // NOLINTNEXTLINE(bugprone-invalid-enum-default-initialization): Vulkan fills it in.
  VkPhysicalDeviceVulkan12Properties properties12{};
  properties12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES;
  VkPhysicalDeviceProperties2 properties{};
  properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
  properties.pNext = &properties12;
  vkGetPhysicalDeviceProperties2(physicalDevice, &properties);
  // Every stage may sample, so the per-stage limit applies as well as the per-set one.
  return {.textures = std::min(properties12.maxDescriptorSetUpdateAfterBindSampledImages,
                               properties12.maxPerStageDescriptorUpdateAfterBindSampledImages),
          .maxAnisotropy = properties.properties.limits.maxSamplerAnisotropy};
}

} // namespace

core::Result<std::unique_ptr<BindlessTable>> BindlessTable::create(Device& device,
                                                                   std::uint32_t capacity) {
  const BindlessLimits limits = bindlessLimits(device.nativeHandles().physicalDevice);
  if (capacity > limits.textures) {
    core::logWarning("the GPU holds {} bindless textures, not {}", limits.textures, capacity);
    capacity = limits.textures;
  }
  if (capacity == 0) {
    return core::fail("the bindless table needs room for at least one texture");
  }

  std::unique_ptr<BindlessTable> table{new BindlessTable{device}};
  table->slots_ = std::make_shared<SlotAllocator>(capacity);
  table->registrations_.resize(capacity);
  auto descriptors = BindlessDescriptors::create(device, capacity, limits.maxAnisotropy);
  if (!descriptors) {
    return std::unexpected{descriptors.error()};
  }
  table->descriptors_ = std::move(*descriptors);
  core::logInfo("bindless table: {} textures", capacity);
  return table;
}

BindlessTable::BindlessTable(Device& device) : device_(&device) {}

BindlessTable::~BindlessTable() = default;

core::Result<TextureId> BindlessTable::add(const Image& image) {
  const auto slot = slots_->acquire();
  if (!slot) {
    return core::fail(std::format("the bindless table is full ({} textures)", slots_->capacity()));
  }
  descriptors_->write(*slot, image.view());
  Registration& registration = registrations_[*slot];
  registration.live = true;
  return TextureId{.index = *slot, .generation = registration.generation};
}

bool BindlessTable::replace(TextureId texture, const Image& image) {
  if (!contains(texture)) {
    core::logWarning("the bindless table has no texture {} (generation {}) to replace",
                     texture.index, texture.generation);
    return false;
  }
  descriptors_->write(texture.index, image.view());
  return true;
}

bool BindlessTable::remove(TextureId texture) {
  if (!contains(texture)) {
    core::logWarning("the bindless table has no texture {} (generation {})", texture.index,
                     texture.generation);
    return false;
  }
  // Ids of the removed texture stop matching at once; its slot is reset and reused only after the
  // frames in flight.
  Registration& registration = registrations_[texture.index];
  registration.live = false;
  ++registration.generation;
  const VkDevice gpu = device_->nativeHandles().device;
  const VkDescriptorSet set = descriptors_->set();
  const VkImageView fallbackView = descriptors_->fallbackView();
  device_->destroyLater([slots = slots_, index = texture.index, gpu, set, fallbackView] {
    writeBindlessView(gpu, set, index, fallbackView);
    slots->release(index);
  });
  return true;
}

bool BindlessTable::contains(TextureId texture) const {
  return texture.valid() && texture.index < registrations_.size() &&
         registrations_[texture.index].live &&
         registrations_[texture.index].generation == texture.generation;
}

VkPipelineLayout BindlessTable::pipelineLayout() const {
  return descriptors_->pipelineLayout();
}

VkDescriptorSet BindlessTable::descriptorSet() const {
  return descriptors_->set();
}

std::uint32_t BindlessTable::capacity() const {
  return slots_->capacity();
}

std::uint32_t BindlessTable::used() const {
  return slots_->used();
}

} // namespace dwe::rhi
