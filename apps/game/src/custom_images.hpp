#pragma once

#include <dwe/core/error.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The player's own images on the phone (Settings > Images): the same files on disk as the desktop
// launcher's (apps/launcher/src-tauri/src/custom_images, docs/guides/custom-images.md), so a pack
// made there works here. They live in one pack of the user layer, <data>/custom-images/pack
// (pack.yaml with id custom_images, map/<map>/background_<variant>.png and
// texture/.../<image>_palette<N>.png), which the game mounts as a mod while "use my images" is on
// (<data>/custom-images/state.json: {"enabled": false} turns it off; on when missing). Plain
// functions on files; the engine checks each image's size against the original when it draws it and
// uses the original (logged) when it does not fit.
namespace dwe::app {

inline constexpr std::string_view CustomImagesFolder = "custom-images";

// Why a file of the .zip is not used.
enum class ImageProblem {
  UnknownName, // its name is no image of the game's layout
  Duplicate,   // another file already gave this image
  NotPng,      // the bytes are not a PNG
  TooBig,      // the PNG is wider or taller than any image the game can use
};

struct ImageFile {
  std::string name;   // its entry in the .zip
  std::string target; // its path in the pack
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};

struct RejectedImage {
  std::string name;
  ImageProblem problem = ImageProblem::UnknownName;
};

// What a .zip holds for the pack.
struct ImageImport {
  std::vector<ImageFile> usable;
  std::vector<RejectedImage> rejected;
  // Entries that are no PNG (a guide, the map list): not looked at.
  std::size_t ignored = 0;
};

// The largest side of an image: 8 times the largest original.
inline constexpr std::uint32_t MaxImageSide = 16384;

// The image a name stands for: the path from the first map/ or texture/ folder on, in lowercase
// (so an export inside another folder still matches), when it is map/<map>/background_<variant>.png
// or texture/.../<image>_palette<N>.png; nothing otherwise.
[[nodiscard]] std::optional<std::string> imageTarget(std::string_view name);

// A PNG's size from its header; nothing when the bytes are not a PNG or a side is 0.
struct PngSize {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};
[[nodiscard]] std::optional<PngSize> pngSize(std::span<const std::byte> bytes);

// Reads the .zip and says which of its files would be used and which would not (changes nothing).
core::Result<ImageImport> inspectImagesZip(const std::filesystem::path& archive);

// Copies the usable files of `import` from the .zip into the pack under `data`, each through a
// temporary file so the pack never holds half an image. Gives how many were copied.
core::Result<std::size_t> applyImagesZip(const std::filesystem::path& archive,
                                         const ImageImport& import,
                                         const std::filesystem::path& data);

// The pack's folder and the number of images in it.
[[nodiscard]] std::filesystem::path customImagesPack(const std::filesystem::path& data);
[[nodiscard]] std::size_t customImageCount(const std::filesystem::path& data);

// Whether the game uses the pack (on when never turned off), and the choice kept.
[[nodiscard]] bool customImagesEnabled(const std::filesystem::path& data);
core::Result<void> setCustomImagesEnabled(const std::filesystem::path& data, bool enabled);

// The pack the game mounts: on and with at least one image; nothing otherwise.
[[nodiscard]] std::optional<std::filesystem::path>
activeCustomImagesPack(const std::filesystem::path& data);

// Deletes every image the player loaded (the whole pack); the choice of using them stays.
core::Result<void> removeCustomImages(const std::filesystem::path& data);

} // namespace dwe::app
