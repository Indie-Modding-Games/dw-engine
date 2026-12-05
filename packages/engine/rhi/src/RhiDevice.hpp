#pragma once

#include <PlatformWindow.hpp>
#include <RhiStartFailure.hpp>
#include <VulkanPath.hpp>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

namespace dwe::rhi {

// Two frames in flight: the CPU records one while the GPU draws the other.
inline constexpr std::size_t FramesInFlight = 2;

struct DeviceDesc {
  // Enables the Khronos validation layer when it is installed, and logs what it reports.
  bool validation = false;
  // Waits for the display refresh before presenting; without it frames are presented as soon as
  // they are ready.
  bool vsync = true;
  // Accepts a Vulkan 1.2 GPU that offers dynamic rendering and synchronization2 through their
  // extensions instead of requiring Vulkan 1.3 core (the launcher's compatibility mode,
  // renderer_requirements.hpp). Off by default.
  bool compatibleMode = false;
  // Stays on the Vulkan 1.3 path even when the driver offers 1.4 (--vulkan13).
  bool forceVulkan13 = false;
  // Where the compiled pipelines are kept between runs (empty: not kept). A file another GPU or
  // driver wrote is ignored.
  std::filesystem::path pipelineCacheFile{};
};

struct HostImageCopy {
  PFN_vkTransitionImageLayout transitionLayout;
  PFN_vkCopyMemoryToImage copyToImage;
};

// One frame being recorded: its command buffer and the swapchain image it draws into.
struct Frame {
  VkCommandBuffer commands;
  VkImage image;
  VkImageView view;
  VkExtent2D extent;
  std::uint32_t imageIndex;
  // Which of the FramesInFlight slots records this frame. The GPU has finished the previous frame
  // of the same slot, so per-frame resources indexed by it (such as the upload ring) are free to
  // reuse.
  std::uint32_t slot;
};

struct ClearColor {
  float red = 0.0F;
  float green = 0.0F;
  float blue = 0.0F;
  float alpha = 1.0F;
};

// The raw Vulkan objects, for third-party renderers (the debug UI) that set themselves up with
// them.
struct NativeHandles {
  VkInstance instance;
  VkPhysicalDevice physicalDevice;
  VkDevice device;
  std::uint32_t queueFamily;
  VkQueue queue;
  VkFormat swapchainFormat;
  std::uint32_t imageCount;
  std::uint32_t apiVersion;
};

class ValidationLog;
struct DeviceState;

// The GPU, its queue and the swapchain of one window. Frames are recorded with dynamic rendering,
// and the swapchain is rebuilt on its own when the window changes size.
class Device {
public:
  // When a GPU cannot make the device on its path, the next one is tried in the same call: 1.4,
  // then 1.3, then the 1.2 compatible mode (nextVulkanAttempt).
  static std::expected<std::unique_ptr<Device>, DeviceStartError>
  create(const platform::Window& window, const DeviceDesc& desc);

  Device(const Device&) = delete;
  Device& operator=(const Device&) = delete;
  Device(Device&&) = delete;
  Device& operator=(Device&&) = delete;
  ~Device();

  // Waits for a free frame and acquires the next swapchain image. Returns nothing when there is
  // nothing to draw into (the window is minimized, or the swapchain was just rebuilt); the caller
  // then skips the frame.
  std::optional<Frame> beginFrame();

  // Starts drawing into the frame's image, cleared to the given color.
  void beginRendering(const Frame& frame, ClearColor clear);
  void endRendering(const Frame& frame);

  // Submits the frame and presents its image.
  void endFrame(const Frame& frame);

  // Runs destroy once the GPU has finished every frame that may use what it destroys: the frames
  // submitted so far and the one being recorded (or the next one, between frames). For objects
  // released while frames are in flight.
  void destroyLater(std::function<void()> destroy);

  // Waits until the GPU has finished all submitted work, then runs everything passed to
  // destroyLater. Call it between frames, never while one is being recorded.
  void waitIdle();

  // Whether the GPU reported the device lost (a reset or a hang): nothing more can be drawn, and
  // beginFrame and waitIdle no longer wait for it.
  [[nodiscard]] bool lost() const;

  [[nodiscard]] NativeHandles nativeHandles() const;

  // Turns vsync on or off while running (DeviceDesc::vsync): the swapchain is rebuilt with the new
  // present mode before the next frame.
  void setVsync(bool vsync);
  [[nodiscard]] bool vsync() const;

  // What the validation layer reported, when it is on (requested in DeviceDesc and installed);
  // null when it is off. It outlives the device for whoever keeps it.
  [[nodiscard]] std::shared_ptr<const ValidationLog> validation() const;

  // The device's parts (device/DeviceState.hpp), for the rest of this module.
  [[nodiscard]] DeviceState& state() const;

private:
  explicit Device(std::unique_ptr<DeviceState> state);

  std::unique_ptr<DeviceState> state_;
};

// Returns true if the GPU samples BC7 textures, in both their UNORM and sRGB formats. Every desktop
// GPU does; without it, textures are uploaded as RGBA8.
[[nodiscard]] bool supportsBc7(const Device& device);

[[nodiscard]] VulkanPath vulkanPath(const Device& device);

// Writes the device's pipeline cache to DeviceDesc::pipelineCacheFile when it grew; the device also
// does it when it is destroyed.
void savePipelineCache(Device& device);

// Bytes of GPU memory the device's allocator holds for live buffers and images, over every heap.
[[nodiscard]] std::uint64_t allocatedBytes(const Device& device);

} // namespace dwe::rhi
