#pragma once

#include <FingerEvent.hpp>
#include <PlatformEvents.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "world_map/WorldMapTour.hpp"

namespace dwe::app {

// The mouse and the fingers on the world map: a drag moves it and throws it, the wheel or two
// fingers zoom, a click chooses, a second one goes in and a long press sets the goal.
class WorldMapPointer {
public:
  // Whether a pixel is the map's own, with no panel over it.
  using OnMap = std::function<bool(glm::vec2)>;

  void handle(const platform::Event& event, WorldMapTour& tour, const OnMap& onMap);
  // The window's size in pixels.
  void touch(const input::touch::FingerEvent& finger, glm::vec2 window, WorldMapTour& tour);
  void update(float seconds, WorldMapTour& tour);

private:
  struct Press {
    glm::vec2 from{0.0F};
    // What it moved since the last frame, and how long ago it last did.
    glm::vec2 pending{0.0F};
    float still = 0.0F;
    float held = 0.0F;
    bool drags = false;
  };
  struct Finger {
    std::uint64_t id = 0;
    glm::vec2 at{0.0F};
  };
  struct Click {
    float age = 0.0F;
    std::string id;
  };

  void move(glm::vec2 to, WorldMapTour& tour, const OnMap& onMap);
  void release(WorldMapTour& tour);
  void click(WorldMapTour& tour);
  [[nodiscard]] float reach(const WorldMapTour& tour) const;

  glm::vec2 at_{0.0F};
  std::optional<Press> press_;
  std::optional<Click> last_;
  std::vector<Finger> fingers_;
  // From the second finger until all are up: the mouse the system makes of them is not one.
  bool pinches_ = false;
  bool byFinger_ = false;
};

} // namespace dwe::app
