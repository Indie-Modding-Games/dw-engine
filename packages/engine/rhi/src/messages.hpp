#pragma once

#include <string_view>

// The log and error messages of rhi, as std::format templates for core::formatMessage.
// Templates take their arguments in the order of their placeholders.
namespace dwe::rhi::messages {

// Host image copy (device.cpp, image.cpp, texture.cpp).
inline constexpr std::string_view HostCopyOutOfDeviceMemory =
    "vulkan: host image copy off for format {} (usage {:#x}): the driver keeps such images out of "
    "video memory, so they are uploaded through a staging buffer";
inline constexpr std::string_view HostCopyImageFailed =
    "vulkan: a {}x{} image for host image copy could not be made ({}); images of format {} are "
    "uploaded through a staging buffer from now on";

} // namespace dwe::rhi::messages
