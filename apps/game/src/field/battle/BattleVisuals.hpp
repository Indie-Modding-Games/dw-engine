#pragma once

#include <dwe/game/battle/hit_particles.hpp>
#include <dwe/game/battle/status_visuals.hpp>

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "field/battle/BattleGlide.hpp"
#include "field/battle/BattleTypes.hpp"

namespace dwe::app {

class ActorPoses;
struct FieldCast;

struct BattleVisualsState {
  std::optional<game::battle::StatusVisuals> statusVisuals;
  std::vector<StatusBody> statusBodies;
  std::optional<game::battle::HitParticles> hitParticles;
  // The status visuals and the hit particles of the battle's last frame, the time since this
  // frame began, and how far update draws from them to this frame's (1: this frame's, as the
  // original; less only with smooth motion).
  std::optional<game::battle::StatusVisuals> statusVisualsFrom;
  std::optional<game::battle::HitParticles> hitParticlesFrom;
  double visualsSeconds = BattleFrameSeconds;
  float visualsProgress = 1.0F;
  std::vector<ShotSprite> flattenedShots;
};

class BattleVisuals {
public:
  BattleVisuals(FieldCast& cast, ActorPoses& actorPoses, BattleVisualsState& state)
      : cast_(cast), actorPoses_(actorPoses), state_(state) {}
  // What the fighters' statuses show over them (game::battle::StatusVisuals), with the fighters by
  // their battle ids; nothing outside a battle (StatusBillboards.cpp).
  // A new frame of them (StatusVisuals::frames one on) keeps the last one's, and the hit
  // particles', for smooth motion to draw between the two (battle_glide.hpp).
  void setStatusVisuals(std::optional<game::battle::StatusVisuals> visuals,
                        std::vector<StatusBody> bodies);
  // The battle's hit sparks, the particles they leave on the fighters and their clouds
  // (game::battle::HitParticles), drawn with the field's effects on the fighters of the last
  // setStatusVisuals; nothing outside a battle (FieldFx.cpp).
  void setHitParticles(std::optional<game::battle::HitParticles> particles) {
    state_.hitParticles = std::move(particles);
  }
  // The shots drawn this frame; none outside a battle.
  void setFlattenedShots(std::vector<ShotSprite> shots) {
    state_.flattenedShots = std::move(shots);
  }
  // The status visuals of the battle's last frame while update draws between it and this one
  // (smooth motion); null otherwise, when each is drawn as its frame has it.
  [[nodiscard]] const game::battle::StatusVisuals* lastStatusFrame() const;
  [[nodiscard]] std::optional<StatusAnchor> statusAnchor(std::size_t fighter) const;

private:
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  BattleVisualsState& state_;
};

} // namespace dwe::app
