#pragma once

#include <dwe/content/picked_image_failure.hpp>

#include <expected>
#include <filesystem>

namespace dwe::content {

// Copies a picked content:// image into `work` as something dwx can open; a path stays as it is.
[[nodiscard]] std::expected<std::filesystem::path, PickedImageFailure>
stagePickedImage(const std::filesystem::path& image, const std::filesystem::path& work);

} // namespace dwe::content
