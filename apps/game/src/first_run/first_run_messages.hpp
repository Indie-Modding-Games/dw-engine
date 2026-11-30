#pragma once

#include <string_view>

// The first start's log and error messages, as std::format templates for core::formatMessage.
namespace dwe::app::first_run::messages {

inline constexpr std::string_view VulkanError = "first run: Vulkan error {}";
inline constexpr std::string_view FileProblem = "first run: {}: {}";
inline constexpr std::string_view NoLanguageList = "first run: {}";
inline constexpr std::string_view NoCjkFont = "first run: no {} ({})";
inline constexpr std::string_view NoFont = "first run: no font ({}), using ImGui's own";
inline constexpr std::string_view NoSdlBackend =
    "could not start the first start screen's SDL backend";
inline constexpr std::string_view NoVulkanBackend =
    "could not start the first start screen's Vulkan backend";
inline constexpr std::string_view OutdatedInstall =
    "first run: the installed content is of another extractor version; reading the disc again";

} // namespace dwe::app::first_run::messages
