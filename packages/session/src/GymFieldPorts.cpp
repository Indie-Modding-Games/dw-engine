#include <CoreLog.hpp>
#include <GymFieldPorts.hpp>
#include <SessionActivities.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

using game::gym::Award;
using game::gym::CourseRules;
using game::gym::GymStats;
using game::gym::Point;

constexpr std::string_view GymTrainFailed = "game: gym: training failed: {}";
// How far from where the camera looks the gym's view reaches, in world units.
constexpr float OffScreenDistance = 1800.0F;

// A world point in the original's axes, as the courses read the partner's position.
Point originalOf(glm::vec3 world) {
  return Point{.x = static_cast<std::int32_t>(world.x), .z = static_cast<std::int32_t>(-world.z)};
}

GymStats statsOf(const game::partner::StatBlock& block) {
  GymStats stats{};
  for (std::size_t stat = 0; stat < stats.size(); ++stat) {
    stats.at(stat) = block.values.at(stat);
  }
  return stats;
}

} // namespace

GymFieldPorts::GymFieldPorts(const GymFieldPortsDesc& desc)
    : GymFieldActors(desc),
      random_(static_cast<std::uint_fast32_t>(desc.session->partner().random().state())) {}

void GymFieldPorts::moveCamera(std::optional<Point> spot, std::int32_t speed) {
  // map.c: tickCameraMovement steps the camera to the target in `speed` frames.
  game::field::Field& field = this->field();
  const glm::vec3 focus = spot ? gymWorldOf(*spot, field.actors().host().state().position.y)
                               : field.actors().host().state().position;
  const double framesPerSecond = session().clock().rules().framesPerSecond;
  field.stage().camera().pan(focus, static_cast<float>(speed / framesPerSecond));
}

void GymFieldPorts::playSound(std::int32_t slot, std::int32_t sound) {
  if (game::story::SoundPort* port = session().audio().sound(); port != nullptr) {
    port->playSound(slot, sound);
  }
}

std::optional<std::int64_t> GymFieldPorts::loopSound(std::int32_t slot, std::int32_t sound) {
  // sound.c: playSound2: the voices are kept until thunkStopSoundMask stops them.
  game::story::SoundPort* port = session().audio().sound();
  if (port == nullptr) {
    return std::nullopt;
  }
  const std::optional<std::int64_t> held = port->playHeldSound(slot, sound);
  if (held) {
    held_.push_back(*held);
  }
  return held;
}

void GymFieldPorts::stopSound(std::int64_t handle) {
  if (game::story::SoundPort* port = session().audio().sound(); port != nullptr) {
    port->stopHeldSound(handle);
  }
  std::erase(held_, handle);
}

void GymFieldPorts::stopHeldSounds() {
  for (const std::int64_t handle : std::vector<std::int64_t>{held_}) {
    stopSound(handle);
  }
}

std::optional<Point> GymFieldPorts::partnerPosition() {
  const Point at = originalOf(field().actors().partner().state().position);
  return Point{.x = at.x - spotOffset().x, .z = at.z - spotOffset().z};
}

void GymFieldPorts::movePartner(Point delta) {
  game::field::Field& field = this->field();
  field.stage().script().place(field.actors().partner().entity(),
                               field.actors().partner().state().position + gymWorldOf(delta, 0.0F));
}

bool GymFieldPorts::partnerOnScreen() {
  // entity.isOnScreen, without the camera's projection: the partner is off screen once it is
  // farther from where the camera looks than the gym's view reaches.
  const game::field::Field& field = this->field();
  glm::vec3 apart =
      field.actors().partner().state().position -
      field.stage().camera().scripted().value_or(field.actors().host().state().position);
  apart.y = 0.0F;
  return glm::length(apart) <= OffScreenDistance;
}

void GymFieldPorts::placePartner(game::gym::Axis axis, std::int32_t value) {
  // In the original's axes: its z is the world's -z.
  game::field::Field& field = this->field();
  glm::vec3 position = field.actors().partner().state().position;
  if (axis == game::gym::Axis::X) {
    position.x = static_cast<float>(value + spotOffset().x);
  } else {
    position.z = -static_cast<float>(value + spotOffset().z);
  }
  field.stage().script().place(field.actors().partner().entity(), position);
}

std::string GymFieldPorts::partnerSpecies() {
  return session().partner().state().species;
}

void GymFieldPorts::closeTextbox() {
  if (desc().story != nullptr) {
    static_cast<void>(desc().story->dialogue().orders().closeBox(0));
  }
}

std::int32_t GymFieldPorts::randomBelow(std::int32_t limit) {
  return std::uniform_int_distribution<std::int32_t>{0, limit - 1}(random_);
}

Award GymFieldPorts::award(const CourseRules& course, std::int32_t slotTenths) {
  GameSession& session = this->session();
  // TRN_saveBaseStats: the box counts from the stats before the session.
  Award award{.before = statsOf(session.partner().state().stats.base), .gains = {}};
  const game::partner::TrainingRules& training = session.rules().partnerRules().training;
  bool upgraded = false;
  if (const auto* place = training.findPlace(course.place);
      place != nullptr && desc().story != nullptr) {
    if (const auto* trained = place->findCourse(course.gains); trained != nullptr) {
      const auto flag = training.upgradeFlags[trained->aptitude];
      const auto set = desc().story->state().trigger(flag);
      upgraded = set && *set;
    }
  }
  bool manual = false;
  if (desc().inventory != nullptr) {
    if (const auto item = desc().inventory->items().handleOf(desc().rules->manualItem)) {
      manual = desc().inventory->inventory().countOf(*item) > 0;
    }
  }
  auto trained = session.activities().train({.place = course.place,
                                             .course = course.gains,
                                             .countsPractice = course.countsPractice,
                                             .slotTenths = slotTenths,
                                             .gymUpgraded = upgraded,
                                             .hasTrainingManual = manual});
  if (!trained) {
    core::logWarning("{}",
                     std::vformat(GymTrainFailed, std::make_format_args(trained.error().message)));
    return award;
  }
  award.gains = statsOf(trained->gains);
  core::logDebug("[port:gym] TRN_award*TrainingGains (trn_reward.c): course {}, upgraded {}, "
                 "manual {}, slot {}",
                 course.id, upgraded, manual, slotTenths);
  awarded(course, award);
  return award;
}

} // namespace dwe::session
