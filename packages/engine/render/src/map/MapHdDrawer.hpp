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

#include <array>
#include <optional>

namespace dwe::render {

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
    MapDrawKit& kit;
  };
  explicit MapHdDrawer(const Parts& parts) : parts_(parts) {}

  void draw(DrawContext& context) override;
  [[nodiscard]] std::optional<TextureScene> scene() const;

private:
  // The quads of one region of the window (x, y, end x, end y), wrapped around the target.
  void addRegion(glm::ivec4 region);
  [[nodiscard]] MapPush push() const;

  Parts parts_;
  std::array<Drawer*, 1> drawers_{this};
};

} // namespace dwe::render
