#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapFlows.hpp>
#include <MapGrit.hpp>
#include <MapHours.hpp>
#include <MapInsects.hpp>
#include <MapJet.hpp>
#include <MapTie.hpp>
#include <MapWater.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The layers of a map (map/<id>/layers.yaml, docs/formats/map-layers.md): the finished picture
// its ground is, what moves over it, what its lamps add and the planes behind and in front of it.
// Lengths and places are background pixels.
namespace dwe::assets {

// The highest `top` of a relight, and the constant of its formula.
inline constexpr float MaxRelightTop = 6.0F;
inline constexpr float RelightOffset = 0.08F;
// The value of a current that stays where it is, and how many more or less are a pixel a second.
inline constexpr float CurrentStill = 128.0F;
inline constexpr float CurrentSteps = 4.0F;

// The ground at an hour: a whole picture, or the day's seen through a small one,
// clamp((day + RelightOffset) * top * light^2 - RelightOffset) on the stored values. With both, the
// small one is for the pieces and planes that have no picture of that hour.
struct MapHourPicture {
  std::string picture;
  std::string relight{};
  float top = 1.0F;

  bool operator==(const MapHourPicture&) const = default;
};

// What a character can walk behind: alpha covers, red is the view depth from near to far.
struct MapCover {
  std::string picture;
  float near = 0.0F;
  float far = 0.0F;

  bool operator==(const MapCover&) const = default;
};

// What a group of lamps adds, in linear light; the pictures have it in at level 1, or not at all
// when it is apart.
struct MapLampLight {
  std::string id;
  std::string picture;
  PerHour<float> strength{1.0F, 1.0F, 1.0F};
  // How far the level strays, 0 to 1, and how often a second.
  float flicker = 0.0F;
  float speed = 1.0F;
  bool on = true;
  bool apart = false;
  // Lit while this trigger of the story is set, whatever `on` says.
  std::optional<std::int32_t> trigger{};

  bool operator==(const MapLampLight&) const = default;
};

enum class MapPieceMove : std::uint8_t { Still, Swing, Sway, Spin, Bob, Drift, Turn };

struct MapPiece {
  MapHourNames picture;
  glm::vec2 position{0.0F};
  glm::vec2 size{0.0F};
  // The top left corner in its sheet; nothing when the sheet lies over the map.
  std::optional<glm::vec2> from{};
  // Sheet pixels per background pixel; nothing for the ground's.
  std::optional<float> scale{};
  // The view depth, or the pixel where it touches the floor.
  std::optional<float> depth{};
  std::optional<glm::vec2> foot{};
  MapPieceMove move = MapPieceMove::Still;
  glm::vec2 pivot{0.0F};
  // Degrees for Swing, pixels for the rest; for a Turn, how far it gets while it goes round once.
  glm::vec2 amount{0.0F};
  // Times a second, and where in its cycle it starts, 0 to 1.
  float speed = 0.0F;
  float phase = 0.0F;
  // The frames of a Turn, and how many the sheet has in a row.
  std::int32_t frames = 1;
  std::int32_t columns = 1;
  // The name the story gives a direction to, for a Turn whose frames are the directions it looks,
  // clockwise; nothing for one that only goes round.
  std::string faces{};
  // Seconds a Turn is away after each round, from and to; 0, never.
  glm::vec2 rest{0.0F};
  // How large the area is round its place where each round of a Turn starts.
  glm::vec2 roam{0.0F};
  PerHour<bool> hours{true, true, true};
  // Has its own light: the hour does not darken it.
  bool glow = false;
  // Moves only while this trigger of the story is set.
  std::optional<std::int32_t> trigger{};
  // It moves with the sprite it stands for.
  MapTie tie{};
  // Which part of that sprite it is once the story breaks it up, from 1; 0, none.
  std::int32_t part = 0;
  // Background pixels: how near the player may come before it goes, and how far it goes. 0, never.
  float shy = 0.0F;
  // Water that rises from it, right in front of its picture.
  std::vector<MapJet> jets{};

  bool operator==(const MapPiece&) const = default;
};

// A picture behind the ground or in front of the characters, centred on the map.
struct MapPlane {
  MapHourNames picture;
  // How much it slides for a pixel of the ground.
  float factor = 1.0F;
  // Picture pixels per background pixel; nothing for the ground's.
  std::optional<float> scale{};
  glm::vec2 offset{0.0F};
  // Pixels a second.
  glm::vec2 drift{0.0F};
  bool repeat = false;
  // The row where a flat sheet, a ceiling of clouds or a sea of them, meets the distance: a row
  // goes slower the nearer it is to it. Nothing for a plane that goes in one piece.
  std::optional<float> horizon{};
  PerHour<float> opacity{1.0F, 1.0F, 1.0F};
  // How much of its opacity comes and goes, 0 to 1.
  float breathe = 0.0F;

  bool operator==(const MapPlane&) const = default;
};

enum class MapPointKind : std::uint8_t { Fireflies, Dust, Leaves };

struct MapPoints {
  MapPointKind kind = MapPointKind::Dust;
  glm::vec2 position{0.0F};
  glm::vec2 size{0.0F};
  std::int32_t count = 0;
  PerHour<bool> hours{true, true, true};

  bool operator==(const MapPoints&) const = default;
};

struct MapLayers {
  // The day's is always there once loaded; a layers.yaml without any lies over the map's own
  // backgrounds (loadMapLayers).
  PerHour<std::optional<MapHourPicture>> hours;
  std::optional<MapCover> cover{};
  // The map's sprite instances that are still drawn beside a cover, which takes the place of the
  // rest: they are cut from the picture the map had before.
  std::vector<std::size_t> keeps;
  std::vector<MapLampLight> lights;
  std::vector<MapPiece> pieces;
  std::vector<MapPlane> far;
  std::vector<MapPlane> front;
  std::vector<MapPoints> points;
  std::vector<MapGrit> grit{};
  std::vector<MapInsects> insects{};
  std::optional<MapWater> water{};
  std::optional<MapFlows> flows{};
  // Which way and how fast the painting of the ground is carried, by pixel, or nothing: red and
  // green are CurrentSteps a pixel a second from CurrentStill, blue how much of it is seen.
  std::string current{};
  // How much of the season's petals and leaves fall on the map, 0 to 1.
  float falling = 1.0F;

  bool operator==(const MapLayers&) const = default;
};

// How many points of a kind, moving pieces, and frames of a turning piece, a map may ask for.
inline constexpr std::int32_t MaxMapPoints = 200;
inline constexpr std::ptrdiff_t MaxMovingPieces = 64;
inline constexpr std::int32_t MaxPieceFrames = 64;
inline constexpr std::size_t MaxLampLights = 4;

// Reads a layers.yaml, strict about its keys and values.
core::Result<MapLayers> parseMapLayers(std::string_view yaml);

} // namespace dwe::assets
