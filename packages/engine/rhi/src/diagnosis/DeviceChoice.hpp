#pragma once

#include <RhiGpuDiagnosis.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::rhi::diagnosis {

// The lowest Vulkan path a device can take.
enum class Floor : std::uint8_t { None, Compatible12, Core13 };

[[nodiscard]] Floor floorOf(const DeviceFacts& device);
// The device the game would draw with: the best kind first, then the higher floor.
[[nodiscard]] std::optional<std::size_t> chooseDevice(const SystemFacts& facts);
// A dedicated GPU the system lists that Vulkan does not, while an integrated one draws.
[[nodiscard]] const AdapterFacts* unusedDedicated(const SystemFacts& facts,
                                                  std::uint32_t chosenVendor);

} // namespace dwe::rhi::diagnosis
