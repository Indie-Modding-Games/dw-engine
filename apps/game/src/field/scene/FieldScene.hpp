#pragma once

#include <FieldClock.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/render/renderer.hpp>

#include <memory>
#include <span>

#include "field/actors/FieldCast.hpp"
#include "field/scene/FieldCore.hpp"
#include "field/scene/FieldSceneDesc.hpp"

namespace dwe::app {

struct FieldParts;

// The field as the player sees it (R2.1-R2.9): the map drawn by MapRenderer with its camera, the
// player and the partner drawn by ModelRenderer with their animations, and game::field moving them.
// The app feeds it intents once per logic tick and draws its drawers in this order: background,
// models (opaque), map depth layers, models (translucent). It knows nothing of input devices or of
// the UI: the app reads its state for those. Only FieldFeature uses it; the parts do the work.
class FieldScene {
public:
  // Loads the field rules, the characters (models/tamer and models/partner) and the start map from
  // the VFS, which must outlive the scene, as must the renderer.
  static core::Result<std::unique_ptr<FieldScene>> create(render::Renderer& renderer,
                                                          const assets::VirtualFileSystem& files,
                                                          const FieldSceneDesc& desc);
  // Prepares the next frame: advances the animations by frameSeconds (not while paused, but the
  // player's and the partner's idle clips behind the game menu: FieldClock; a time-of-day fade
  // under way goes on), places the characters between the last two ticks (alpha from
  // core::FixedStep) and points the camera at the player, except while the player walks out of the
  // map.
  void update(double frameSeconds, float alpha, features::field::FieldClock clock);
  // What a scene does to the picture; a default FieldStage gives the field its own back.
  void setStage(const FieldStage& stage);
  // One logic tick of the field with this intent. The owner of the game clock advances it next, by
  // the time the field played (Field::gameTimeRan), and then calls finishTick. Online, the host
  // intent drives story/world interactions; each guest's intent only moves that guest's
  // FieldPlayer through the same Field simulation (#352).
  void tick(const game::field::FieldInput& input, std::span<const GuestFieldIntent> guests,
            float seconds);
  // Ends the tick: follows the clock's time of day, and loads the map of a warp the player stepped
  // on, keeping the partner.
  void finishTick();
  [[nodiscard]] FieldCore& core() { return core_; }
  [[nodiscard]] const FieldCore& core() const { return core_; }
  [[nodiscard]] FieldParts& parts() { return *parts_; }
  [[nodiscard]] const FieldParts& parts() const { return *parts_; }
  FieldScene(const FieldScene&) = delete;
  FieldScene(FieldScene&&) = delete;
  FieldScene& operator=(const FieldScene&) = delete;
  FieldScene& operator=(FieldScene&&) = delete;
  ~FieldScene();

private:
  explicit FieldScene(const assets::VirtualFileSystem& files);

  FieldCore core_;
  FieldCast cast_;
  std::unique_ptr<FieldParts> parts_;
};

} // namespace dwe::app
