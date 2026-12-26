#pragma once

#include <RhiGpuDiagnosis.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <string_view>

namespace dwe::rhi {

// The device features every path needs. The selection (requireRendererFeatures), the facts read
// from a GPU and the diagnosis all walk these lists, so none can ask for something another forgets.
template <typename Features>
struct RequiredFeature {
  std::string_view name;
  VkBool32 Features::* vulkan;
  bool DeviceCaps::* cap;
};

inline constexpr std::array RequiredCoreFeatures{
    RequiredFeature<VkPhysicalDeviceFeatures>{.name = "samplerAnisotropy",
                                              .vulkan =
                                                  &VkPhysicalDeviceFeatures::samplerAnisotropy,
                                              .cap = &DeviceCaps::samplerAnisotropy},
    // The shaders hold buffer device addresses as uint64_t (skinned_model.slang,
    // scene_grade.slang).
    RequiredFeature<VkPhysicalDeviceFeatures>{.name = "shaderInt64",
                                              .vulkan = &VkPhysicalDeviceFeatures::shaderInt64,
                                              .cap = &DeviceCaps::shaderInt64},
};

// Descriptor indexing for the bindless texture table, buffer device addresses for per-frame data
// and depth-only attachment layouts for the depth target (apps/docs/architecture/render.md).
inline constexpr std::array RequiredVulkan12Features{
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "descriptorIndexing",
        .vulkan = &VkPhysicalDeviceVulkan12Features::descriptorIndexing,
        .cap = &DeviceCaps::descriptorIndexing},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "runtimeDescriptorArray",
        .vulkan = &VkPhysicalDeviceVulkan12Features::runtimeDescriptorArray,
        .cap = &DeviceCaps::runtimeDescriptorArray},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "descriptorBindingPartiallyBound",
        .vulkan = &VkPhysicalDeviceVulkan12Features::descriptorBindingPartiallyBound,
        .cap = &DeviceCaps::descriptorBindingPartiallyBound},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "descriptorBindingSampledImageUpdateAfterBind",
        .vulkan = &VkPhysicalDeviceVulkan12Features::descriptorBindingSampledImageUpdateAfterBind,
        .cap = &DeviceCaps::descriptorBindingSampledImageUpdateAfterBind},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "descriptorBindingUpdateUnusedWhilePending",
        .vulkan = &VkPhysicalDeviceVulkan12Features::descriptorBindingUpdateUnusedWhilePending,
        .cap = &DeviceCaps::descriptorBindingUpdateUnusedWhilePending},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "shaderSampledImageArrayNonUniformIndexing",
        .vulkan = &VkPhysicalDeviceVulkan12Features::shaderSampledImageArrayNonUniformIndexing,
        .cap = &DeviceCaps::shaderSampledImageArrayNonUniformIndexing},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "bufferDeviceAddress",
        .vulkan = &VkPhysicalDeviceVulkan12Features::bufferDeviceAddress,
        .cap = &DeviceCaps::bufferDeviceAddress},
    RequiredFeature<VkPhysicalDeviceVulkan12Features>{
        .name = "separateDepthStencilLayouts",
        .vulkan = &VkPhysicalDeviceVulkan12Features::separateDepthStencilLayouts,
        .cap = &DeviceCaps::separateDepthStencilLayouts},
};

template <typename Features, typename List>
void requireAll(const List& list, Features& features) {
  for (const auto& feature : list) {
    features.*feature.vulkan = VK_TRUE;
  }
}

template <typename Features, typename List>
void readAll(const List& list, const Features& features, DeviceCaps& caps) {
  for (const auto& feature : list) {
    caps.*feature.cap = features.*feature.vulkan == VK_TRUE;
  }
}

} // namespace dwe::rhi
