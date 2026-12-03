#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

// How alike two captured frames are, for the autotests that change the graphics options while a
// map shows (apps/docs/architecture/render.md, «Checking a frame»). A different look (lighting, colours,
// filters, antialiasing, render scale) keeps both measures low; a corrupted frame (coloured noise
// over the scene) raises its fine detail several times.
namespace dwe::render {

// An 8-bit RGBA frame, row by row from the top left (rhi::CapturedImage).
struct FrameView {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::span<const std::byte> pixels;
};

struct FrameDifference {
  // The mean colour difference of the frames' FrameGrid cells, from 0 (the same) to 1.
  double layout = 0.0;
  // The frame's fine detail (the mean difference between neighbouring pixels) over the reference's.
  double detail = 1.0;
};

// Cells across and down that `layout` compares, whatever the frames' sizes.
inline constexpr std::uint32_t FrameGridColumns = 32;
inline constexpr std::uint32_t FrameGridRows = 18;

[[nodiscard]] FrameDifference compareFrames(const FrameView& reference, const FrameView& frame);

struct FrameLimits {
  double layout = 0.08;
  double detail = 1.6;
};

// Whether the frame passes for the reference: both measures within the limits, the detail either
// way (a frame gone flat fails as well).
[[nodiscard]] bool framesAlike(const FrameDifference& difference, const FrameLimits& limits);

} // namespace dwe::render
