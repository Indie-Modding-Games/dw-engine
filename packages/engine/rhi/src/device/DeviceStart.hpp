#pragma once

#include <PlatformWindow.hpp>
#include <RhiDevice.hpp>
#include <RhiStartFailure.hpp>
#include <RhiValidationLog.hpp>
#include <VulkanPath.hpp>

#include <expected>
#include <memory>
#include <optional>

#include "device/DeviceState.hpp"

namespace dwe::rhi {

// One attempt of Device::create on the floor and path `desc` asks for, its validation messages
// going to `validation` (when desc.validation asks for the layer). `reached` is the path it had
// chosen when it failed after selecting a GPU.
std::expected<std::unique_ptr<DeviceState>, DeviceStartError>
startDevice(const platform::Window& window, const DeviceDesc& desc,
            const std::shared_ptr<ValidationLog>& validation, std::optional<VulkanPath>& reached);

} // namespace dwe::rhi
