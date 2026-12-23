#pragma once

#include <WorldChartLabels.hpp>
#include <WorldChartView.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <vector>

namespace dwe::app {

struct WorldMapScene;

// The names on the world map, which look for their places again when the zoom, the marks or their
// texts change, and keep whole on the screen when it comes to rest.
class WorldMapLabels {
public:
  [[nodiscard]] const std::vector<game::world_chart::Label>&
  place(const WorldMapScene& scene, const std::optional<glm::vec2>& plate);

private:
  struct Seen {
    int zoom = 0;
    game::world_chart::Level level = game::world_chart::Level::Island;
    glm::vec2 screen{0.0F};
    float textSize = 0.0F;
    std::size_t texts = 0;
    // The plate's corner from the player and its size.
    glm::ivec2 plate{0};
    glm::ivec2 plateSize{0};
    std::vector<glm::vec2> marks;
    // Where the screen's corner came to rest over the chart, and how many panels were over it.
    glm::ivec2 corner{0};
    std::size_t panels = 0;

    friend bool operator==(const Seen&, const Seen&) = default;
  };

  [[nodiscard]] Seen seenOf(const WorldMapScene& scene,
                            const std::optional<glm::vec2>& plate) const;

  std::optional<Seen> seen_;
  std::vector<game::world_chart::Label> labels_;
};

} // namespace dwe::app
