#pragma once

#include <GymFieldActors.hpp>

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace dwe::session {

// A course's ports on the field and the session. The story holds the field while a course runs (it
// waits for the gym), so the actors move as a script moves them (GymFieldActors), the camera pans
// as a script pans it, the sounds play and the session trains the partner. What only the game draws
// (the map's objects, the effects, the screen's rows) is a subclass's. Everything in the
// description must outlive the ports.
class GymFieldPorts : public GymFieldActors {
public:
  explicit GymFieldPorts(const GymFieldPortsDesc& desc);

  void moveCamera(std::optional<game::gym::Point> spot, std::int32_t speed) override;
  void playSound(std::int32_t slot, std::int32_t sound) override;
  std::optional<std::int64_t> loopSound(std::int32_t slot, std::int32_t sound) override;
  void stopSound(std::int64_t handle) override;
  std::optional<game::gym::Point> partnerPosition() override;
  void movePartner(game::gym::Point delta) override;
  bool partnerOnScreen() override;
  void placePartner(game::gym::Axis axis, std::int32_t value) override;
  std::string partnerSpecies() override;
  void closeTextbox() override;
  std::int32_t randomBelow(std::int32_t limit) override;
  game::gym::Award award(const game::gym::CourseRules& course, std::int32_t slotTenths) override;

  // A course that never reached its end (the screen goes with the map) leaves no voice behind.
  void stopHeldSounds();

protected:
  // What an award adds for the screen, such as the brains course's new orders and moves.
  virtual void awarded(const game::gym::CourseRules& /*course*/,
                       const game::gym::Award& /*award*/) {}

private:
  std::vector<std::int64_t> held_;
  // Only the clouds' scatter and the moves taught are random; seeded from the partner's numbers, a
  // replayed game does the same.
  std::minstd_rand random_;
};

} // namespace dwe::session
