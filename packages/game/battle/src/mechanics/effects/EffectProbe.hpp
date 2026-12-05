#pragma once

#include <EffectBodies.hpp>

#include <cstddef>
#include <vector>

namespace dwe::game::battle {

// The battle's flight probe (EffectRunner::touchBodies): whether the hit checks test the bodies,
// the fighters they touched in order, and how many times the scripts turned their source to its
// target.
struct EffectProbe {
  bool on = false;
  std::vector<EffectTouch> touched;
  std::size_t facings = 0;
};

} // namespace dwe::game::battle
