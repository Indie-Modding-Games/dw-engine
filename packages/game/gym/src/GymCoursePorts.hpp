#pragma once

#include <GymCourseTypes.hpp>
#include <GymRules.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::game::gym {

// What a course does with its actors: their clips, facing and walks.
class GymActorPorts {
public:
  GymActorPorts() = default;
  GymActorPorts(const GymActorPorts&) = delete;
  GymActorPorts& operator=(const GymActorPorts&) = delete;
  GymActorPorts(GymActorPorts&&) = delete;
  GymActorPorts& operator=(GymActorPorts&&) = delete;
  virtual ~GymActorPorts() = default;

  // tamerSetState and partnerSetState: the actors are the course's while training, the player's
  // after.
  virtual void setTraining(bool training) = 0;
  virtual void animate(Actor actor, std::int32_t animation) = 0;
  // anim.c: animFlag 2: the actor's clip plays on where it stands (applyRootMomentum skips its
  // root motion) until cleared or the next animate (startAnimation resets animFlag).
  virtual void holdInPlace(Actor actor, bool held) = 0;
  // Whether the actor's animation reached its last frame (anim.animFrame >= frameCount).
  [[nodiscard]] virtual bool animationEnded(Actor actor) = 0;
  // 4096 per turn.
  virtual void face(Actor actor, std::int32_t angle) = 0;
  // entityLookAtLocation, both ways.
  virtual void faceEachOther() = 0;
  // entityLookAtLocation: `actor` turns to `target`.
  virtual void lookAt(Actor actor, Actor target) = 0;
  // tickEntityWalkTo: one frame of a walk to a spot; with no spot, the partner walks back to the
  // tamer. True once there.
  virtual bool walk(Actor actor, std::optional<Point> spot) = 0;
};

// Where the partner is and what it is, for the courses that move it themselves.
class GymPartnerPorts {
public:
  GymPartnerPorts() = default;
  GymPartnerPorts(const GymPartnerPorts&) = delete;
  GymPartnerPorts& operator=(const GymPartnerPorts&) = delete;
  GymPartnerPorts(GymPartnerPorts&&) = delete;
  GymPartnerPorts& operator=(GymPartnerPorts&&) = delete;
  virtual ~GymPartnerPorts() = default;

  // getDrawPosition of the top of the partner's head: its background pixel row, if known.
  [[nodiscard]] virtual std::optional<std::int32_t> partnerHeadRow() = 0;
  [[nodiscard]] virtual std::optional<Point> partnerPosition() = 0;
  virtual void movePartner(Point delta) = 0;
  // Whether the partner is drawn on screen (entity.isOnScreen).
  [[nodiscard]] virtual bool partnerOnScreen() = 0;
  // Puts the partner at another x or z, where it runs on from.
  virtual void placePartner(Axis axis, std::int32_t value) = 0;
  [[nodiscard]] virtual std::string partnerSpecies() = 0;
};

// The map objects a course moves, shows and restarts.
class GymObjectPorts {
public:
  GymObjectPorts() = default;
  GymObjectPorts(const GymObjectPorts&) = delete;
  GymObjectPorts& operator=(const GymObjectPorts&) = delete;
  GymObjectPorts(GymObjectPorts&&) = delete;
  GymObjectPorts& operator=(GymObjectPorts&&) = delete;
  virtual ~GymObjectPorts() = default;

  // storeMapObjectPosition and loadMapObjectPosition: the objects go back where they were stored.
  virtual void storeObjects(const ObjectGroup& group) = 0;
  virtual void restoreObjects(const ObjectGroup& group) = 0;
  virtual void moveObjects(const ObjectGroup& group, ObjectMove move) = 0;
  // setMapObjectsFlag: hidden or shown.
  virtual void showObjects(const ObjectGroup& group, bool shown) = 0;
  // resetMapObjectAnimation: their sprites play again from the first frame.
  virtual void restartObjects(const ObjectGroup& group) = 0;
  // MAP_TILE_DATA.objects[object].y: where an object is now, in background pixels.
  [[nodiscard]] virtual std::optional<std::int32_t> objectRow(std::int32_t object) = 0;
};

// The camera, the sounds, the effects and the textbox around a course.
class GymStagePorts {
public:
  GymStagePorts() = default;
  GymStagePorts(const GymStagePorts&) = delete;
  GymStagePorts& operator=(const GymStagePorts&) = delete;
  GymStagePorts(GymStagePorts&&) = delete;
  GymStagePorts& operator=(GymStagePorts&&) = delete;
  virtual ~GymStagePorts() = default;

  // createCameraMovement: to a spot, or back to the tamer with no spot.
  virtual void moveCamera(std::optional<Point> spot, std::int32_t speed) = 0;
  virtual void playSound(std::int32_t slot, std::int32_t sound) = 0;
  // sound.c: playSound2 and thunkStopSoundMask: a sound whose voices play until stopped (the
  // waterfall, the log's hits, the treadmill). A handle to stop it, or nothing when it did not
  // play.
  virtual std::optional<std::int64_t> loopSound(std::int32_t slot, std::int32_t sound) = 0;
  virtual void stopSound(std::int64_t handle) = 0;
  // createCloudFX, createParticleFX and removeAllCloudFX.
  virtual void addCloud(Point at) = 0;
  virtual void addParticle(Point3 at) = 0;
  virtual void removeClouds() = 0;
  // closeBox(0): closes the story's textbox (the roulette's "Slot Game" help).
  virtual void closeTextbox() = 0;
};

// The session's dice and its award.
class GymSessionPorts {
public:
  GymSessionPorts() = default;
  GymSessionPorts(const GymSessionPorts&) = delete;
  GymSessionPorts& operator=(const GymSessionPorts&) = delete;
  GymSessionPorts(GymSessionPorts&&) = delete;
  GymSessionPorts& operator=(GymSessionPorts&&) = delete;
  virtual ~GymSessionPorts() = default;

  // randomLimit: 0 to limit - 1.
  virtual std::int32_t randomBelow(std::int32_t limit) = 0;
  // Trains the partner with the roulette's result in tenths (0 for none).
  virtual Award award(const CourseRules& course, std::int32_t slotTenths) = 0;
};

// What a course asks of the field, the actors, the sound and the screen. The game implements it;
// a course knows none of them.
class GymPorts : public GymActorPorts,
                 public GymPartnerPorts,
                 public GymObjectPorts,
                 public GymStagePorts,
                 public GymSessionPorts {};

} // namespace dwe::game::gym
