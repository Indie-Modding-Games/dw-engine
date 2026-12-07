#pragma once

#include <AnimationChibi.hpp>
#include <ModelData.hpp>

#include "chibi/ChibiDetect.hpp"

namespace dwe::animation::chibi {

// Fits the rig of a classified model to the profile: the rig stays inactive for a model within the
// original's range (or for a shape the profile lacks), and any other gets factors that bring each
// ratio into the range, the size that keeps it as big as it was, and its feet back on the floor.
void fitChibiRig(const assets::ModelData& model, const Detected& found,
                 const ChibiOverride* override, const ChibiProfile& profile, ChibiRig& rig);

} // namespace dwe::animation::chibi
