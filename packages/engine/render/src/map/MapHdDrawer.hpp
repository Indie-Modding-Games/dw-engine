#pragma once

#include <MapColors.hpp>
#include <MapView.hpp>
#include <RenderDrawer.hpp>
#include <Renderer.hpp>

#include <map/MapContent.hpp>
#include <map/MapDrawKit.hpp>
#include <map/MapHdPass.hpp>
#include <map/MapHdTarget.hpp>
#include <map/MapHdUpscale.hpp>
#include <map/MapLayeredPicture.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

class MapGroundLight;

// HD scenery's background pass (MapHdScenery::scene): filters the background's colours, or
// resamples the upscaled background, into the HD target where the window shows it.
class MapHdDrawer final : public Drawer {
public:
  struct Parts {
    const MapContent& content;
    const MapColors& colors;
    const MapView& view;
    const MapHdPass& hd;
    MapHdTarget& target;
    const MapHdUpscale& upscale;
    MapLayeredPicture& layered;
    const MapGroundLight& ground;
    MapDrawKit& kit;
  };
  explicit MapHdDrawer(const Parts& parts) : parts_(parts) {}

  [[nodiscard]] glm::vec2 lampSide(glm::vec3 feet) const;
  void draw(DrawContext& context) override;
  [[nodiscard]] std::optional<TextureScene> scene() const;
  [[nodiscard]] std::optional<glm::vec3> groundLight(glm::vec3 feet) const;

private:
  // Where regions of the window (x, y, end x, end y) are in the target, wrapped around it.
  [[nodiscard]] std::vector<LayeredRegion> wrapped(std::span<const glm::ivec4> regions) const;
  // The ground of a map in layers where it is new, and its water everywhere.
  void drawLayered(DrawContext& context, std::span<const glm::ivec4> regions);
  void addQuad(const LayeredRegion& region);
  [[nodiscard]] MapPush push() const;

  Parts parts_;
  std::array<Drawer*, 1> drawers_{this};
};

} // namespace dwe::render
