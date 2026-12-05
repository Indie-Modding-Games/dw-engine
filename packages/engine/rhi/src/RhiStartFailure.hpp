#pragma once

#include <CoreError.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::rhi {

enum class StartStage : std::uint8_t { Window, Instance, Surface, SelectGpu, Device, Running };

// Where the game's own start failed (Device::create, the window, an early device lost).
struct StartFailure {
  StartStage stage = StartStage::Device;
  // A VkResult, VK_SUCCESS when the failure was not one.
  std::int32_t result = 0;
  std::string message;
};

// Why Device::create failed, with the last stage of any attempt that named one, for the diagnosis
// the game writes when it cannot start.
struct DeviceStartError : core::Error {
  std::optional<StartFailure> start;
};

} // namespace dwe::rhi
