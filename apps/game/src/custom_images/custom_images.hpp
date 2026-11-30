#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>

#include "custom_images_constants.hpp"

namespace dwe::app {

// The pack of the player's own images in the user's data folder `data`.
[[nodiscard]] std::filesystem::path customImagesPack(const std::filesystem::path& data);
// The number of images in the pack.
[[nodiscard]] std::size_t customImageCount(const std::filesystem::path& data);

// Whether the game uses the pack (on when never turned off).
[[nodiscard]] bool customImagesEnabled(const std::filesystem::path& data);

// The pack the game mounts: on and with at least one image; nothing otherwise.
[[nodiscard]] std::optional<std::filesystem::path>
activeCustomImagesPack(const std::filesystem::path& data);

} // namespace dwe::app
