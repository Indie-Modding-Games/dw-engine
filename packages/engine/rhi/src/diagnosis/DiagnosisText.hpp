#pragma once

#include <RhiGpuDiagnosis.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::rhi::diagnosis {

constexpr std::uint32_t Nvidia = 0x10de;
constexpr std::uint32_t Amd = 0x1002;
constexpr std::uint32_t AmdCpu = 0x1022;
constexpr std::uint32_t Intel = 0x8086;
constexpr std::uint64_t MiB = 1024ULL * 1024ULL;

[[nodiscard]] std::string apiText(std::uint32_t version);
[[nodiscard]] bool atLeast(std::uint32_t version, std::uint32_t major, std::uint32_t minor);
[[nodiscard]] std::string joined(const std::vector<std::string>& items);
[[nodiscard]] std::string lower(std::string_view text);
[[nodiscard]] bool contains(std::string_view text, std::string_view part);
[[nodiscard]] bool matches(std::string_view text, const char* pattern);
[[nodiscard]] std::string_view vendorName(std::uint32_t vendorId);
[[nodiscard]] std::string_view familyName(GpuFamilySupport support);
[[nodiscard]] std::string resultName(std::int32_t result);

} // namespace dwe::rhi::diagnosis
