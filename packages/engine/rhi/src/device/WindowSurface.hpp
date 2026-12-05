#pragma once

#include <PlatformWindow.hpp>

#include <vulkan/vulkan.h>

#include <optional>
#include <span>
#include <string>

namespace dwe::rhi {

// The instance extensions the window system needs; nullopt when it has no Vulkan.
[[nodiscard]] std::optional<std::span<const char* const>> windowInstanceExtensions();
// Creates the window's surface; on false, windowSystemError says why.
[[nodiscard]] bool createWindowSurface(const platform::Window& window, VkInstance instance,
                                       VkSurfaceKHR& surface);
// The window system's last error.
[[nodiscard]] std::string windowSystemError();

} // namespace dwe::rhi
