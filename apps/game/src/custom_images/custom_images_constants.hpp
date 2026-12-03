#pragma once

#include <string_view>

namespace dwe::app {

// The player's own images in the user's data folder (apps/docs/guides/custom-images.md):
// <data>/custom-images/pack, and the launcher's on/off switch in <data>/custom-images/state.json.
inline constexpr std::string_view CustomImagesFolder = "custom-images";
inline constexpr std::string_view CustomImagesPackFolder = "pack";
inline constexpr std::string_view CustomImagesStateFile = "state.json";
inline constexpr std::string_view CustomImagesEnabledKey = "enabled";
inline constexpr std::string_view CustomImagesOff = "false";
inline constexpr std::string_view CustomImageExtension = ".png";

} // namespace dwe::app
