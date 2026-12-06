#pragma once

#include <filesystem>
#include <optional>

namespace dwe::platform {

// The Android app's internal storage, where the APK puts the team's packs; nothing elsewhere.
std::optional<std::filesystem::path> androidFilesFolder();

} // namespace dwe::platform
