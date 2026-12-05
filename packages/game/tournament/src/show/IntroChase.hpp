#pragma once

#include <Tournament.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

#include "show/IntroCast.hpp"
#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// STD_startCameraChase, STD_tickCameraChase, STD_updateCameraLerp: the intro's camera. It waits
// beside the fighter on its side while the name comes in, then chases the run, swinging up and
// round to the fighter's front as it closes in on its mark, where the fighter strikes its pose.
class IntroChase {
public:
  // STD_startCameraChase(entity, dist, side): fighter `f` waits in its stance.
  void start(IntroCast& cast, std::size_t f);
  // The name is in: the run starts (once).
  void startRun(IntroCast& cast, std::size_t f);
  void tick(IntroCast& cast, std::size_t f, const std::optional<ShowBones>& bones);
  // STD_applyEntityViewpoint while the camera waits beside it: it looks at the fighter's feet,
  // two thirds of its height up.
  void lookAtFeet(const IntroCast& cast, std::size_t f, const std::optional<ShowBones>& bones);
  // The confirm button: the fighter goes to its mark in its stance.
  void cut(IntroCast& cast, std::size_t f);
  // The run is over and the fighter strikes its pose.
  [[nodiscard]] bool over() const { return timer_ < 0; }
  [[nodiscard]] ShowView view() const { return view_; }

private:
  // The first stretch of the run, the camera still beside the fighter; false once it is past.
  bool follow(const IntroCast& cast, std::size_t f, const std::optional<ShowBones>& bones);
  void closeIn(IntroCast& cast, std::size_t f, const std::optional<ShowBones>& bones);

  // STD_INTRO_CAMERA_CHASE: -1 once the run is over, 0 while the name comes in, 20 on.
  std::int32_t timer_ = 0;
  std::int32_t phase_ = 0;
  ArenaPoint from_;
  ShowView view_;
};

} // namespace dwe::game::tournament
