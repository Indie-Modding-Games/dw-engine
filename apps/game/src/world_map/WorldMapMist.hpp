#pragma once

#include <Renderer.hpp>
#include <WorldChartFog.hpp>
#include <WorldChartPlan.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "world_map/WorldMapErrand.hpp"

namespace dwe::app {

// The mist's mask on the GPU. The renderer must outlive it.
class WorldMapMist {
public:
  explicit WorldMapMist(render::Renderer& renderer) : renderer_{&renderer} {}
  WorldMapMist(const WorldMapMist&) = delete;
  WorldMapMist& operator=(const WorldMapMist&) = delete;
  WorldMapMist(WorldMapMist&&) = delete;
  WorldMapMist& operator=(WorldMapMist&&) = delete;
  ~WorldMapMist();

  // Works out the mist on a thread of its own; `update` takes it in when it is ready.
  void cover(const game::world_chart::Visit& visit);
  void update();
  // False while the last `cover` is on its way: what it hides must not be drawn yet.
  [[nodiscard]] bool ready() const { return !coming_.started(); }
  [[nodiscard]] std::optional<std::uint32_t> texture() const;
  // The part of the chart it covers.
  [[nodiscard]] const game::world_chart::Box& box() const { return box_; }

private:
  struct Mask {
    game::world_chart::Box box;
    glm::uvec2 size;
    std::vector<std::byte> pixels;
  };

  static Mask maskOf(const game::world_chart::FogMask& fog);
  void drop();

  render::Renderer* renderer_;
  WorldMapErrand<Mask> coming_;
  std::optional<rhi::TextureId> texture_;
  game::world_chart::Box box_;
};

} // namespace dwe::app
