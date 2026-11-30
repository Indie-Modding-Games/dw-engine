#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>

// The player's own images (the launcher's Images page, apps/launcher/src-tauri/src/custom_images,
// docs/guides/custom-images.md). They live in one pack of the user layer, <data>/custom-images/pack
// (pack.yaml with id custom_images, map/<map>/background_<variant>.png and
// texture/.../<image>_palette<N>.png), which the game mounts as a mod while "use my images" is on
// (<data>/custom-images/state.json: {"enabled": false} turns it off; on when missing). The engine
// checks each image's size against the original when it draws it and uses the original (logged)
// when it does not fit.
namespace dwe::app {

inline constexpr std::string_view CustomImagesFolder = "custom-images";

// The pack's folder and the number of images in it.
[[nodiscard]] std::filesystem::path customImagesPack(const std::filesystem::path& data);
[[nodiscard]] std::size_t customImageCount(const std::filesystem::path& data);

// Whether the game uses the pack (on when never turned off).
[[nodiscard]] bool customImagesEnabled(const std::filesystem::path& data);

// The pack the game mounts: on and with at least one image; nothing otherwise.
[[nodiscard]] std::optional<std::filesystem::path>
activeCustomImagesPack(const std::filesystem::path& data);

} // namespace dwe::app
