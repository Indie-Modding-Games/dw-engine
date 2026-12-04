#pragma once

#include <dwe/game/gym/course_flow.hpp>
#include <dwe/game/gym/gym_rules.hpp>
#include <dwe/session/gym_field_ports.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "GymScreenDesc.hpp"

namespace dwe::app {

// The course's ports on the game: the field's and the session's (session::GymFieldPorts), and what
// the screen draws: the map's objects, the effects and the rows of the partner's head.
class GymPorts final : public session::GymFieldPorts {
public:
  GymPorts(const GymScreenDesc& desc, const game::gym::GymRules& rules,
           std::vector<GymNotice>& notices);

  bool animationEnded(game::gym::Actor actor) override;
  void storeObjects(const game::gym::ObjectGroup& group) override;
  void restoreObjects(const game::gym::ObjectGroup& group) override;
  void moveObjects(const game::gym::ObjectGroup& group, game::gym::ObjectMove move) override;
  void showObjects(const game::gym::ObjectGroup& group, bool shown) override;
  void restartObjects(const game::gym::ObjectGroup& group) override;
  std::optional<std::int32_t> objectRow(std::int32_t object) override;
  std::optional<std::int32_t> partnerHeadRow() override;
  // efe.c: createCloudFX, createParticleFX(0, 0, point, NULL, 0) and removeAllCloudFX, from the
  // training's routine, one of the original's objects.
  void addCloud(game::gym::Point at) override;
  void addParticle(game::gym::Point3 at) override;
  void removeClouds() override;

protected:
  [[nodiscard]] float clipGroundSpeed(scene::Entity entity, std::uint32_t clip) const override;
  void awarded(const game::gym::CourseRules& course, const game::gym::Award& award) override;

private:
  const GymScreenDesc* desc_;
  std::vector<GymNotice>* notices_;
  std::vector<glm::vec2> stored_;
};

} // namespace dwe::app
