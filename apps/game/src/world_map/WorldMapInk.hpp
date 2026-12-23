#pragma once

#include <WorldChart.hpp>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::app {

using game::world_chart::Box;

[[nodiscard]] inline glm::vec4 faded(glm::vec4 color, float alpha) {
  color.a *= alpha;
  return color;
}

// How world_map.slang makes the pixels of a vertex.
enum class MapInk : std::uint32_t {
  Picture,
  Stroke,
  Disc,
  Fill,
  Sea,
  Mist,
};

struct MapVertex {
  glm::vec2 position{0.0F};
  glm::vec2 local{0.0F};
  glm::vec4 shape{0.0F};
  glm::vec4 color{1.0F};
  glm::uvec2 textures{0U};
  MapInk kind = MapInk::Fill;
};

struct MapStroke {
  float width = 1.0F;
  glm::vec4 color{1.0F};
  // A dash's length and its gap; a round dot with no length, a whole line with no gap.
  float dash = 0.0F;
  float gap = 0.0F;
  // How far along its pattern it starts.
  float phase = 0.0F;
  // How far it fades past its edge, for a glow.
  float softness = 0.0F;
};

struct MapPictureInk {
  std::uint32_t texture = 0;
  float alpha = 1.0F;
  // The mask that says where the picture is sea, and the part of it this piece covers.
  std::optional<std::uint32_t> sea;
  Box seaPart{.min = {0.0F, 0.0F}, .max = {1.0F, 1.0F}};
};

// The vertices of a frame of the world map, in pixels, in the order they are drawn.
class WorldMapInk {
public:
  void clear() { vertices_.clear(); }
  [[nodiscard]] std::span<const MapVertex> vertices() const { return vertices_; }

  // The whole screen; `seen` is the part of the chart on it.
  void sea(const Box& screen, const Box& seen);
  void picture(const Box& pixels, const MapPictureInk& ink);
  void mist(const Box& pixels, const Box& units, std::uint32_t mask, std::uint32_t cloud);
  // A line through points, with round dashes.
  void stroke(std::span<const glm::vec2> points, const MapStroke& style);
  void disc(glm::vec2 middle, float radius, glm::vec4 color);
  void ring(glm::vec2 middle, float radius, float width, glm::vec4 color);
  // Triangles of a colour, three points each.
  void fill(std::span<const glm::vec2> triangles, glm::vec4 color);

private:
  void quad(const Box& pixels, const Box& local, MapVertex pattern);

  std::vector<MapVertex> vertices_;
};

} // namespace dwe::app
