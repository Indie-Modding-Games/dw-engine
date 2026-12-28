#pragma once

#include <AssetsImage.hpp>

namespace dwe::assets {
struct MapDocument;
}

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::ui {

// A marker on the minimap, in world space: a position on the ground and the direction it faces.
struct MinimapMarker {
  float x = 0.0F;
  float z = 0.0F;
  float facingX = 0.0F;
  float facingZ = -1.0F;
};

// What a cell of the minimap shows.
enum class MinimapCell : std::uint8_t {
  Blocked,  // walls and everything outside the walkable area: left transparent
  Walkable, // floor, including triggers that are not exits
  Exit,     // a trigger that leads to another map
};

// The map's own picture, for the ground of the minimap: opaque, and small (a few texels a cell).
struct MinimapPicture {
  assets::Image image;
  // Where the ground of the grid falls on it: (column, row, 1) times these rows gives u * w, v * w
  // and w, with u and v from 0 to 1 over the picture.
  std::array<float, 9> fromGrid{};

  [[nodiscard]] bool empty() const { return image.width == 0 || image.height == 0; }
};

// The walkable area of a map, as plain values: the minimap knows nothing of map files or of the
// game. Rows go along +Z and columns along +X in world space, so the image has -Z at the top.
struct MinimapGrid {
  int columns = 0;
  int rows = 0;
  std::vector<MinimapCell> cells; // row by row, columns * rows
  float cellSize = 100.0F;        // world units per cell
  // World position of the corner of cell (0, 0) with the smallest x and z.
  float originX = 0.0F;
  float originZ = 0.0F;
  MinimapPicture picture{};
};

// The minimap grid of a map: cells with the blocked bit are walls, warp triggers (110 + exit) whose
// warp leads to a map are exits, and every other cell is floor (map_collision.c, tamer.c:
// checkMapInteraction). `stepExits` are the step triggers (51-79) whose script changes the map
// when the player steps on them, as gias00's south edge (section 51: warp_to): exits too. The grid
// covers the map's 100 x 100 collision cells in world space, cell (column, row) starting at
// ((column - 50) * 100, (row - 50) * 100).
[[nodiscard]] MinimapGrid minimapGridOf(const assets::MapDocument& map,
                                        std::span<const std::int32_t> stepExits = {});

// The part of the grid the minimap image shows and how it maps to the world; it may reach past the
// grid, where nothing is open.
struct MinimapLayout {
  int firstColumn = 0;
  int firstRow = 0;
  int columns = 0;
  int rows = 0;
  int pixelsPerCell = 1;
  float cellSize = 100.0F;
  float originX = 0.0F;
  float originZ = 0.0F;
};

// Where a world position falls on the minimap image, from 0 to 1 on each axis (u to the right, v
// down); outside that range when the position is outside the image.
struct MinimapPoint {
  float u;
  float v;
};

// What the marks of the minimap are told apart by, in any tint.
enum class MinimapShape : std::uint8_t {
  Player,  // an arrow pointing up
  Partner, // a drop pointing up
  Enemy,   // a horned head
  Item,    // a square on its corner
  Talker,  // a speech bubble
  Shop,    // a stall
  Door,    // an arch
  North,
  Sun,
  Moon,
};

// A mark: white with a dark outline, so a tint (RCSS image-color) colours only its inside. size is
// its side in pixels.
[[nodiscard]] assets::Image buildMinimapMark(MinimapShape shape, std::uint32_t size);

// The marks the game places besides the characters': who there is to talk to, and the ways out.
enum class MinimapMarkKind : std::uint8_t { Talker, Shop, Door };
struct MinimapMark {
  float x = 0.0F;
  float z = 0.0F;
  MinimapMarkKind kind = MinimapMarkKind::Talker;
  // Out of the disc's view it waits on the rim, and is not hidden.
  bool pinned = false;

  bool operator==(const MinimapMark&) const = default;
};

[[nodiscard]] MinimapPoint locateOnMinimap(const MinimapLayout& layout, float worldX, float worldZ);

// The round HUD minimap (an engine improvement; the original has none) shows a disc of the map,
// north-up: world -Z at the top, as the image is. The original's cameras are
// fixed per map and cut between angles within one, so a map turned with the camera would jump at
// every cut and one turned with the player's facing would disagree with the fixed screen; north-up
// keeps each map's shape the same wherever the camera looks.
// The disc's window on the map image, in image coordinates (0 to 1 on each axis): its centre and
// its radius along u and along v (they differ when the image is not square).
struct MinimapDiscView {
  MinimapPoint centre{.u = 0.5F, .v = 0.5F};
  float radiusU = 0.5F;
  float radiusV = 0.5F;
};

[[nodiscard]] MinimapDiscView minimapDiscView(const MinimapLayout& layout, float centreX,
                                              float centreZ, float viewRadius);

// Where a world position falls on the disc: x to the right and y down, 0 at the centre and 1 at
// the rim. A position farther than `rim` is pinned to it, in its direction, so a partner out of
// view still shows on the edge.
struct MinimapDiscPoint {
  float x = 0.0F;
  float y = 0.0F;
  bool pinned = false;
};

// How far out a mark goes, in parts of the disc's radius, so it stays whole inside: one farther is
// out of view, and waits there or is hidden.
inline constexpr float MinimapMarkRim = 0.86F;

[[nodiscard]] MinimapDiscPoint locateOnDisc(float centreX, float centreZ, float viewRadius,
                                            float worldX, float worldZ, float rim);

// The angle to rotate an up-pointing marker so it points along a world-space facing direction on
// the XZ plane, in degrees clockwise.
[[nodiscard]] float minimapHeading(float directionX, float directionZ);

} // namespace dwe::ui
