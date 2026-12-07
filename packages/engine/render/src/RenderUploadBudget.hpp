#pragma once

#include <RhiTypes.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::render {

// The share of a frame's upload memory queued texture copies leave free: the passes upload their
// per-frame data (the map's vertices, the models' matrices) after the copies, into the same memory.
inline constexpr std::size_t DrawUploadShare = 4;

// Whether a queued texture copy of `bytes` goes into this frame's upload memory, of which `used` of
// `perFrame` bytes are taken, keeping `reserve` free for the passes. Copies that do not go wait
// for the next frame. One that would not go even in an empty frame with the reserve kept goes as
// the frame's first copy, in what is left: alone, so the next frames are not starved of it.
[[nodiscard]] constexpr bool textureCopyFits(std::size_t used, std::size_t bytes,
                                             std::size_t perFrame, std::size_t reserve,
                                             bool firstCopy) {
  if (used + bytes + reserve <= perFrame) {
    return true;
  }
  return firstCopy && bytes + reserve > perFrame && used + bytes <= perFrame;
}

// The alignment of a texture copy's source in the upload memory: one RGBA8 pixel.
inline constexpr std::size_t PixelAlignment = 4;

// The rows of a queued texture write that go in one copy. A write that fits a frame's upload memory
// goes whole, as it always did; a larger one, which no frame could take, is split into bands of
// what a frame holds next to the passes' reserve (perFrame / DrawUploadShare), one row at least.
[[nodiscard]] constexpr std::uint32_t textureBandRows(std::size_t rowBytes, std::uint32_t rows,
                                                      std::size_t perFrame) {
  if (rowBytes == 0 || rows == 0 || (rowBytes * rows) + PixelAlignment <= perFrame) {
    return rows;
  }
  const std::size_t room = perFrame - (perFrame / DrawUploadShare) - PixelAlignment;
  return static_cast<std::uint32_t>(std::clamp<std::size_t>(room / rowBytes, 1, rows));
}

// The bands of textureBandRows a write into `region` goes in, top to bottom.
[[nodiscard]] inline std::vector<rhi::Rect>
textureBands(const rhi::Rect& region, std::size_t rowBytes, std::size_t perFrame) {
  const std::uint32_t bandRows = textureBandRows(rowBytes, region.height, perFrame);
  std::vector<rhi::Rect> bands;
  for (std::uint32_t row = 0; row < region.height; row += bandRows) {
    bands.push_back({.x = region.x,
                     .y = region.y + static_cast<std::int32_t>(row),
                     .width = region.width,
                     .height = std::min(bandRows, region.height - row)});
  }
  return bands;
}

} // namespace dwe::render
