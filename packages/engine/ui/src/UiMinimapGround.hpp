#pragma once

#include <AssetsImage.hpp>
#include <UiMinimap.hpp>

#include <cstdint>
#include <optional>
#include <stop_token>

namespace dwe::ui {

// What the minimap shows of a map: a map whose open ground fits in the disc stands still, whole and
// centred; a wider one follows the player, and stops at the ground's edges. North is up.
struct MinimapStage {
  // The part of the grid the disc can ever show.
  MinimapLayout layout;
  // World units from the disc's centre to its rim.
  float viewRadius = 0.0F;
  bool still = true;
  // The world places the disc's centre keeps between; the same one twice when it stands still.
  float minX = 0.0F;
  float maxX = 0.0F;
  float minZ = 0.0F;
  float maxZ = 0.0F;

  [[nodiscard]] float centreX(float playerX) const;
  [[nodiscard]] float centreZ(float playerZ) const;
};

// The grid without its scraps: the largest open area, the others a way out or a fair size makes
// worth showing, and the exits that touch them. On a wide map a post or a stone is not left out
// either.
[[nodiscard]] MinimapGrid minimapGroundOf(MinimapGrid grid);

// The stage of a grid; none when nothing is open in it.
[[nodiscard]] std::optional<MinimapStage> minimapStageOf(const MinimapGrid& grid);

// How the ground is painted. Colours are straight RGBA; the strengths go from 0 to 1.
struct MinimapGroundStyle {
  // A glassy light blue with light edges, over the disc's own fill.
  std::uint32_t floor = 0x86BCE2B0;
  std::uint32_t edge = 0xE8F6FFFF;
  std::uint32_t exit = 0xFFB547FF;
  // How much of the map's picture shows on the ground, and round it.
  float picture = 0.0F;
  float around = 0.0F;
  // What the picture's brightness is multiplied by on the ground, and round it.
  float gain = 1.0F;
  float dim = 0.4F;

  bool operator==(const MinimapGroundStyle&) const = default;
};

// Paints the stage's part of the grid with a smooth outline, `pixelsPerCell` pixels a cell. It
// takes longer than a frame on a phone: made on a thread, it gives up, with no image, when asked to
// stop.
[[nodiscard]] assets::Image paintMinimapGround(const MinimapGrid& grid, const MinimapStage& stage,
                                               const MinimapGroundStyle& style, int pixelsPerCell,
                                               const std::stop_token& stop = {});

} // namespace dwe::ui
