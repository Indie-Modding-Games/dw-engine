#pragma once

#include <cstddef>
#include <string_view>

namespace dwe::content::disc_image {

// What Android's file picker gives instead of a path.
inline constexpr std::string_view ContentAddressScheme = "content://";

inline constexpr std::string_view CueExtension = ".cue";
inline constexpr std::string_view IsoExtension = ".iso";

// The names a staged copy of a picked image takes.
inline constexpr std::string_view StagedBinName = "disc.bin";
inline constexpr std::string_view StagedIsoName = "disc.iso";
inline constexpr std::string_view StagedCueName = "disc.cue";

inline constexpr std::size_t RawSectorSize = 2352;
inline constexpr std::size_t CookedSectorSize = 2048;

inline constexpr std::string_view CueFileCommand = "FILE ";
// The CUE sheet of a single-track raw image: its .bin's name and the sector size.
inline constexpr std::string_view RawImageCueSheet =
    "FILE \"{}\" BINARY\n  TRACK 01 MODE2/{}\n    INDEX 01 00:00:00\n";

} // namespace dwe::content::disc_image
