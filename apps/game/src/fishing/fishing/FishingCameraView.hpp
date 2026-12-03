#pragma once

#include <dwe/game/fishing/fishing.hpp>
#include <dwe/render/map_camera.hpp>

#include <optional>

namespace dwe::app {

// The map's screen as the fishing sees it (FISH_projectPoint): background pixels from its optical
// centre, which is the middle of the background. The fishing's points on the screen are anywhere on
// the background (FISH_screenLeft(0) to FISH_screenRight(0x140)), not only in the visible window:
// FISH_randomPointInSpot places fish in spots the view does not show.
class FishingCameraView final : public game::fishing::FishingView {
public:
  explicit FishingCameraView(const render::MapCamera& camera)
      : camera_{&camera}, centre_{camera.desc().backgroundSize * 0.5F} {}

  [[nodiscard]] std::optional<glm::vec2> toScreen(glm::vec3 world) const override;
  [[nodiscard]] std::optional<glm::vec3> toGround(glm::vec2 screen) const override;
  [[nodiscard]] glm::vec2 screenMin() const override { return -centre_; }
  [[nodiscard]] glm::vec2 screenMax() const override { return centre_; }
  // The view's centre keeps the visible window on the background; on an axis the background does
  // not fill, it stays in the middle.
  [[nodiscard]] game::fishing::ViewRange viewRange() const override;
  [[nodiscard]] glm::ivec2 viewCentre() const override;

private:
  const render::MapCamera* camera_;
  glm::vec2 centre_;
};

} // namespace dwe::app
