#pragma once

#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

namespace dwe::render {

// How the pieces, planes and lamps of a map in layers move, from the seconds that map has run.
// Nothing here is stepped, so it is the same at any frame rate.

// Where a background pixel of the piece at rest is now.
glm::vec2 movedPixel(const assets::MapPiece& piece, glm::vec2 pixel, double seconds);

// How many strips the piece is cut into to bend.
std::uint32_t stripsOf(const assets::MapPiece& piece);
// How far the piece may get from its place at rest, in background pixels.
float reachOf(const assets::MapPiece& piece);
// Whether a swaying piece bends along its height, from a root above or below it, or its width.
bool bendsAlongHeight(const assets::MapPiece& piece);

// The round a Turn is in at a moment, and how far on it is, 0 to 1; under 0 while it is away.
struct PieceRound {
  std::int64_t round = 0;
  double age = 0.0;
};
PieceRound roundOf(const assets::MapPiece& piece, double seconds);
// How much of it is there, by how much there is of each hour; one that only comes at some hours, or
// now and then, is not in a map at rest.
float presenceOf(const assets::MapPiece& piece, const assets::PerHour<float>& hours, double seconds,
                 bool living);

// A turning piece shows a frame of its sheet and, over it, the next one coming in.
struct TurnFrame {
  std::int32_t frame = 0;
  std::int32_t next = 0;
  float nextOpacity = 0.0F;
};
TurnFrame turnFrame(const assets::MapPiece& piece, double seconds);
// Of a piece whose frames are directions, the nearest alone, so that two are never seen.
TurnFrame facingFrame(const assets::MapPiece& piece, double turns);

// The level of a burning lamp, about 1.
float lampLevel(const assets::MapLampLight& light, std::size_t lamp, double seconds);

// Whether it is lit in the evening and put out at dawn: one that is about as strong by day burns
// on.
bool comesInTheEvening(const assets::MapLampLight& light);

// What a lamp at this level adds to the hour's picture, in parts of its own.
float lampChange(const assets::MapLampLight& light, float level, float strength);
// The same for one that comes in the evening, where the evening has not lit it and where it has.
struct EveningLamp {
  float out = 0.0F;
  float lit = 0.0F;
};
EveningLamp eveningLamp(const assets::MapLampLight& light, float level, float strength);
// Whether a piece stands where the lamps' pictures, taken without it, hold what is behind.
bool foreignToLamps(const assets::MapPiece& piece, std::span<const assets::MapLampLight> lights);

// How much of a plane's opacity is there, and how far it has drifted.
float breathOf(const assets::MapPlane& plane, double seconds);
// A plane that repeats goes on for ever; any other leaves on one side and comes back on the other.
glm::vec2 driftOf(const assets::MapPlane& plane, glm::vec2 planeSize, glm::vec2 mapSize,
                  double seconds);
// The part of a plane's picture that may be read, first and last uv: one that repeats has no sides.
glm::vec4 readPart(const assets::MapPlane& plane);
// How wide a row is of the one farthest from the horizon, for a plane whose picture is `height`
// high from `top`: 1 there and 0 at the horizon, and 1 everywhere without a horizon.
float rowWidth(const assets::MapPlane& plane, float top, float height, float y);

} // namespace dwe::render
