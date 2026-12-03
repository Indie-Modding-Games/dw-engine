#pragma once

#include <dwe/core/error.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/rhi/device.hpp>

#include <filesystem>
#include <optional>
#include <string>

#include "../options.hpp"

namespace dwe::app {

// Whether this start asks for the player's disc first: a normal game whose content folder was not
// named with --content and has no base pack yet, or holds an install of another extractor version.
[[nodiscard]] bool needsFirstRun(const Options& options);

// The game's first start (apps/docs/guides/beta-linux.md#first-start): installs the player's disc
// and gives back the content folder it installed, or nothing when the player quits.
core::Result<std::optional<std::filesystem::path>>
runFirstRun(platform::Platform& platform, platform::Window& window, rhi::Device& device,
            const std::optional<std::string>& language);

} // namespace dwe::app
