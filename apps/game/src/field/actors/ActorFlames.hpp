#pragma once

#include <cstdint>
#include <optional>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FlameTexture.hpp"

namespace dwe::app {

struct FieldCast;
struct FieldCore;

class ActorFlames {
public:
  ActorFlames(FieldCore& core, FieldCast& cast) : core_(core), cast_(cast) {}
  // anim.c: animateEntityTexture: steps the original's frame count by `seconds` and puts the
  // frame's flame strip on every flame species shown (flame_texture.hpp).
  void advanceFlames(double seconds);

private:
  void flickerFlames(const FieldActor& actor, std::uint32_t strip);
  FieldCore& core_;
  FieldCast& cast_;
  // PLAYTIME_FRAMES for the flames (advanceFlames) and the time toward its next frame.
  std::uint64_t flameFrame_ = 0;
  double flameSeconds_ = 0.0;
  // Read from the species' folders the first time a flame could show.
  std::optional<FlameWidths> widths_;
};

} // namespace dwe::app
