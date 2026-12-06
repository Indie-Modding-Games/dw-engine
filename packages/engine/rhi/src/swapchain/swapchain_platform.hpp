#pragma once

namespace dwe::rhi {

// How the system's presentation differs (apps/docs/modules/engine/rhi.md, "Swapchain").
struct SwapchainPlatform {
  // SUBOPTIMAL asks for a new swapchain (desktop); Android answers it to every turned frame.
  bool suboptimalIsStale;
  // A swapchain that cannot be made means the window's surface is gone (Android in background).
  bool failedSwapchainLosesSurface;
  // The compositor turns the image, so the swapchain is never pre-transformed.
  bool identityPreTransform;
  // The images take the window's size when the surface reports the panel's orientation.
  bool windowSizedImages;
};

#ifdef __ANDROID__
inline constexpr SwapchainPlatform ThisSwapchainPlatform{.suboptimalIsStale = false,
                                                         .failedSwapchainLosesSurface = true,
                                                         .identityPreTransform = true,
                                                         .windowSizedImages = true};
#else
inline constexpr SwapchainPlatform ThisSwapchainPlatform{.suboptimalIsStale = true,
                                                         .failedSwapchainLosesSurface = false,
                                                         .identityPreTransform = false,
                                                         .windowSizedImages = false};
#endif

} // namespace dwe::rhi
