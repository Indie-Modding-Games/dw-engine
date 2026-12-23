#pragma once

#include <WorldChart.hpp>

#include <cstdint>

namespace dwe::game::world_chart {

// What the map shows at each zoom: the lands, the zones of one, or the places of a zone.
enum class Level : std::uint8_t {
  World,
  Island,
  Zone,
};

// The screen the map fills, in pixels. `unit` is how many pixels a pixel of a 1920 x 1080 screen
// takes, and `compact` says the screen is a phone's, with no room for panels at its sides.
struct Screen {
  glm::vec2 size{1920.0F, 1080.0F};
  float unit = 1.0F;
  bool compact = false;
};

// How the chart fits a screen: its zooms, in pixels per unit, and its edges.
class Frame {
public:
  // `world` is all there is to see; `home` the land that fills the screen at the island level.
  Frame(const Box& world, const Box& home, const Screen& screen);

  [[nodiscard]] const Screen& screen() const { return screen_; }
  [[nodiscard]] const Box& home() const { return home_; }
  [[nodiscard]] float homeScale() const { return homeScale_; }
  [[nodiscard]] float leastScale() const;
  [[nodiscard]] float mostScale() const;
  [[nodiscard]] Level levelAt(float scale) const;
  [[nodiscard]] Frame on(const Screen& screen) const { return {world_, home_, screen}; }
  // Where the middle of the screen may be.
  [[nodiscard]] Box limits(float scale) const;
  // The zoom a box fits at and how far the middle moves aside, with room for the card of what is
  // chosen when it is open.
  [[nodiscard]] float fitScale(const Box& box, bool cardOpen) const;
  [[nodiscard]] glm::vec2 cardShift(float scale) const;

private:
  Box world_;
  Box home_;
  Screen screen_;
  float homeScale_;
};

// Where the chart is seen from: the point at the middle of the screen and the pixels per unit.
struct View {
  Frame frame;
  glm::vec2 centre{0.0F};
  float scale = 1.0F;

  [[nodiscard]] Level level() const { return frame.levelAt(scale); }
  [[nodiscard]] glm::vec2 toScreen(glm::vec2 point) const;
  [[nodiscard]] glm::vec2 toChart(glm::vec2 pixel) const;
  // The part of the chart on screen.
  [[nodiscard]] Box visible() const;
};

} // namespace dwe::game::world_chart
