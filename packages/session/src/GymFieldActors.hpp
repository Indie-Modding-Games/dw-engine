#pragma once

#include <Field.hpp>
#include <GameSession.hpp>
#include <GymCourseFlow.hpp>
#include <GymRules.hpp>
#include <InventoryAdapter.hpp>
#include <SceneWorld.hpp>
#include <StoryAdapter.hpp>

#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace dwe::session {

struct GymFieldPortsDesc {
  GameSession* session = nullptr;
  game::field::Field* field = nullptr;
  const game::gym::GymRules* rules = nullptr;
  // The story's flags (a gym's upgrades) and its textbox, and the bag (the training manual):
  // without them, no upgrade, no manual and no textbox to close.
  StoryAdapter* story = nullptr;
  InventoryAdapter* inventory = nullptr;
};

// The actor ports of a course on the field: the actors move, turn, animate and hold their clips as
// a script moves them, while the course holds the field. GymFieldPorts adds the rest.
class GymFieldActors : public game::gym::GymPorts {
public:
  explicit GymFieldActors(const GymFieldPortsDesc& desc) : desc_(desc) {}

  void setTraining(bool training) override;
  void animate(game::gym::Actor actor, std::int32_t animation) override;
  void holdInPlace(game::gym::Actor actor, bool held) override;
  void face(game::gym::Actor actor, std::int32_t angle) override;
  void lookAt(game::gym::Actor actor, game::gym::Actor target) override;
  void faceEachOther() override;
  bool walk(game::gym::Actor actor, std::optional<game::gym::Point> spot) override;

  // Co-op (#460): the machine's spot the host granted. Spot 0 is the course's own; the others stand
  // beside it, and the course sees its partner as on its own spot.
  void setSpot(std::uint8_t spot);
  [[nodiscard]] game::gym::Point spotOffset() const { return offset_; }

protected:
  // The ground speed of a clip of the entity's model, 0 without one: the walks go at the speed of
  // the walk clip (anim.c: applyRootMomentum).
  [[nodiscard]] virtual float clipGroundSpeed(scene::Entity entity, std::uint32_t clip) const = 0;

  [[nodiscard]] const GymFieldPortsDesc& desc() const { return desc_; }
  [[nodiscard]] game::field::Field& field() const { return *desc_.field; }
  [[nodiscard]] GameSession& session() const { return *desc_.session; }

private:
  // The last clip's ground speed (anim.c: applyRootMomentum); a clip without one walks at the
  // field's walk speed.
  [[nodiscard]] float walkSpeed(game::gym::Actor actor) const;

  GymFieldPortsDesc desc_;
  // Whether the course holds the field itself; each actor's walk and last clip (player, partner).
  bool ownHold_ = false;
  std::array<bool, 2> walks_{};
  std::array<std::optional<std::uint32_t>, 2> clips_{};
  game::gym::Point offset_{};
};

// The field entity and position of a course's actor; the teacher is NPC_ENTITIES[0], if the map
// has it.
[[nodiscard]] std::optional<scene::Entity> gymEntityOf(const game::field::Field& field,
                                                       game::gym::Actor actor);
[[nodiscard]] std::optional<glm::vec3> gymPositionOf(const game::field::Field& field,
                                                     game::gym::Actor actor);

// Where a co-op machine's spot stands from the course's own, in the original's units (#460): far
// enough apart that two partners on side spots never overlap.
[[nodiscard]] game::gym::Point gymSpotOffset(std::uint8_t spot);

// The gym's points are in the original's axes (gym.yaml), whose z runs the other way to the
// world's: a course spot taken as a world point sent the partner and the camera off the map.
[[nodiscard]] glm::vec3 gymWorldOf(game::gym::Point spot, float height);

} // namespace dwe::session
