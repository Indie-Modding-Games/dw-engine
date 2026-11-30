#pragma once

#include <cstdint>

namespace dwe::content {

// How a picked image is handed to dwx: as an .iso, as a raw .bin behind a CUE sheet, or not at all.
enum class ImageKind : std::uint8_t { Iso, RawBin, RefusedCue };

} // namespace dwe::content
