#include "device/WindowSurface.hpp"

#include <SDL3/SDL_vulkan.h>

namespace dwe::rhi {

std::optional<std::span<const char* const>> windowInstanceExtensions() {
  Uint32 count = 0;
  const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&count);
  if (extensions == nullptr) {
    return std::nullopt;
  }
  return std::span{extensions, count};
}

bool createWindowSurface(const platform::Window& window, VkInstance instance,
                         VkSurfaceKHR& surface) {
  return SDL_Vulkan_CreateSurface(window.sdlWindow(), instance, nullptr, &surface);
}

std::string windowSystemError() {
  return SDL_GetError();
}

} // namespace dwe::rhi
