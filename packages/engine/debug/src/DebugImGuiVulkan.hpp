#pragma once

#include <RhiDevice.hpp>

#include <imgui_impl_vulkan.h>

#include <cstdint>

namespace dwe::debug {

// The setup of ImGui's Vulkan backend on a device: dynamic rendering to its swapchain's format,
// `descriptors` textures, at least `minImageCount` images and `check` for every Vulkan result.
// Only for a target that links ImGui itself.
ImGui_ImplVulkan_InitInfo imguiVulkanInfo(const rhi::NativeHandles& handles,
                                          std::uint32_t descriptors, std::uint32_t minImageCount,
                                          void (*check)(VkResult));

} // namespace dwe::debug
