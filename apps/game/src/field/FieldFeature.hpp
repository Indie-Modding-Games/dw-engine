#pragma once

#include <FieldActorsPort.hpp>
#include <FieldClock.hpp>
#include <FieldQueries.hpp>
#include <FieldWarpsPort.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/render/renderer.hpp>

#include <memory>
#include <span>

#include "field/scene/FieldSceneDesc.hpp"
#include "field/scene/FieldStage.hpp"

namespace dwe::app {

class FieldScene;
struct FieldParts;

// The field the rest of the game holds: its ticks and frames, the field's logic, its parts and the
// ports the other features read and drive it through (FieldQueries, FieldActorsPort,
// FieldWarpsPort).
class FieldFeature {
public:
  // Loads the field rules, the characters and the start map from the VFS, which must outlive the
  // feature, as must the renderer.
  static core::Result<std::unique_ptr<FieldFeature>> create(render::Renderer& renderer,
                                                            const assets::VirtualFileSystem& files,
                                                            const FieldSceneDesc& desc);
  FieldFeature(const FieldFeature&) = delete;
  FieldFeature(FieldFeature&&) = delete;
  FieldFeature& operator=(const FieldFeature&) = delete;
  FieldFeature& operator=(FieldFeature&&) = delete;
  ~FieldFeature();

  void tick(const game::field::FieldInput& input, float seconds);
  void tick(const game::field::FieldInput& input, std::span<const GuestFieldIntent> guests,
            float seconds);
  void finishTick();
  void update(double frameSeconds, float alpha, features::field::FieldClock clock);
  void setStage(const FieldStage& stage);
  [[nodiscard]] game::field::Field& field();
  [[nodiscard]] const game::field::Field& field() const;
  [[nodiscard]] FieldParts& parts();
  [[nodiscard]] const FieldParts& parts() const;
  [[nodiscard]] const features::field::FieldQueries& queries() const;
  [[nodiscard]] features::field::FieldActorsPort& actorsPort();
  [[nodiscard]] features::field::FieldWarpsPort& warps();

private:
  explicit FieldFeature(std::unique_ptr<FieldScene> scene);

  std::unique_ptr<FieldScene> scene_;
};

} // namespace dwe::app
