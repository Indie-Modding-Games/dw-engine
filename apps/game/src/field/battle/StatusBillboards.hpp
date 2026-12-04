#pragma once

#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_renderer.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

class BattleVisuals;
struct BattleVisualsState;
struct FieldCast;
struct FieldCore;
struct StatusAnchor;
struct StunLook;

// The status visuals' images (by palette) and models. A skin's pack
// may hold an image larger than the original's: `texelScale` of its texels make one of the
// original's.
struct StatusTexture {
  std::size_t texture = 0;
  float texelScale = 1.0F;
};

class StatusBillboards {
public:
  StatusBillboards(FieldCore& core, FieldCast& cast, BattleVisuals& battleVisuals,
                   BattleVisualsState& battleVisualsState)
      : core_(core), cast_(cast), battleVisuals_(battleVisuals),
        battleVisualsState_(battleVisualsState) {}
  void addStatusBillboards(std::vector<render::MapBillboard>& billboards);
  // A flattened fighter's paper sprite (model.c: renderFlatDigimon).
  void addFlatFighterBillboards(std::vector<render::MapBillboard>& billboards);

private:
  void addBubbles(std::vector<render::MapBillboard>& billboards, const render::MapCamera& camera);
  void addStuns(std::vector<render::MapBillboard>& billboards, const render::MapCamera& camera);
  void addStun(std::vector<render::MapBillboard>& billboards, const render::MapCamera& camera,
               const StatusAnchor& anchor, const StunLook& look);
  std::optional<StatusTexture> statusTexture(std::string_view image, std::int32_t palette);
  FieldCore& core_;
  FieldCast& cast_;
  BattleVisuals& battleVisuals_;
  BattleVisualsState& battleVisualsState_;
  std::map<std::pair<std::string, std::int32_t>, std::optional<StatusTexture>, std::less<>>
      statusTextures_;
};

} // namespace dwe::app
