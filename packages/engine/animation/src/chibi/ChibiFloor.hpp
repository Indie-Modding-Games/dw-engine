#pragma once

#include <AnimationChibi.hpp>
#include <ModelData.hpp>

#include "chibi/ChibiDetect.hpp"
#include "chibi/ChibiRestPose.hpp"

namespace dwe::animation::chibi {

// Puts a reshaped model on the floor again: a model that flies keeps the height of its lowest
// point in the rest pose; one that stands gets the points that stay on the floor on every frame,
// and what would go through the floor in the rest pose is shortened a step at a time.
void settleOnFloor(const assets::ModelData& model, const Detected& found, ChibiRig& rig,
                   RestPose& pose);

} // namespace dwe::animation::chibi
