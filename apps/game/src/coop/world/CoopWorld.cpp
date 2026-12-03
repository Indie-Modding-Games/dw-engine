#include "coop/world/CoopWorld.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace dwe::app {

namespace {

namespace coop = game::coop;

std::uint16_t yawUnitsOf(float yaw) {
  constexpr double Tau = std::numbers::pi_v<double> * 2.0;
  double turn = std::fmod(static_cast<double>(yaw), Tau);
  if (turn < 0.0) {
    turn += Tau;
  }
  return static_cast<std::uint16_t>(std::lround(turn * 65536.0 / Tau) & 0xFFFF);
}

coop::Motion coopMotionOf(scene::Motion motion) {
  switch (motion) {
  case scene::Motion::Idle:
    return coop::Motion::Idle;
  case scene::Motion::Walk:
    return coop::Motion::Walk;
  case scene::Motion::Run:
    return coop::Motion::Run;
  }
  return coop::Motion::Idle;
}

std::int32_t clampedCoordinate(float value) {
  const float bounded =
      std::clamp(std::isfinite(value) ? value : 0.0F, -static_cast<float>(coop::MaxWorldCoordinate),
                 static_cast<float>(coop::MaxWorldCoordinate));
  return static_cast<std::int32_t>(std::lround(bounded));
}

} // namespace

coop::PlayerPose coopPoseOf(std::string mapId, const game::field::CharacterState& state) {
  return {.mapId = std::move(mapId),
          .x = clampedCoordinate(state.position.x),
          .y = clampedCoordinate(state.position.y),
          .z = clampedCoordinate(state.position.z),
          .yaw = yawUnitsOf(state.yaw),
          .motion = coopMotionOf(state.motion),
          .teleports = static_cast<std::uint8_t>(state.placements % coop::TeleportWrap)};
}

scene::Motion sceneMotionOf(coop::Motion motion) {
  switch (motion) {
  case coop::Motion::Idle:
    return scene::Motion::Idle;
  case coop::Motion::Walk:
    return scene::Motion::Walk;
  case coop::Motion::Run:
    return scene::Motion::Run;
  }
  return scene::Motion::Idle;
}

assets::SpawnPoint coopSpawnOf(const coop::PlayerPose& pose) {
  return {.position = {static_cast<float>(pose.x), static_cast<float>(pose.y),
                       static_cast<float>(pose.z)},
          .yaw = static_cast<float>(pose.yaw) * (std::numbers::pi_v<float> * 2.0F) / 65536.0F};
}

game::field::CharacterState fieldStateOf(const coop::TrackedPose& pose) {
  return {.position = {pose.x, pose.y, pose.z},
          .yaw = pose.yaw,
          .motion = sceneMotionOf(pose.motion),
          .placements = pose.teleports};
}

bool coopPlayerHere(const game::field::Field& field, std::span<const coop::PlayerId> here,
                    coop::PlayerId player) {
  return !field.mapId().empty() && !field.mapChangePending() &&
         std::ranges::find(here, player) != here.end();
}

} // namespace dwe::app
