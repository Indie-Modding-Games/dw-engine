#pragma once

#include <AnimationChibi.hpp>
#include <ModelData.hpp>

#include "chibi/ChibiDetect.hpp"

namespace dwe::animation::chibi {

// Fills the rig's nodes and meshes from its classification and proportions.
void shapeRig(const assets::ModelData& model, const Detected& found, ChibiRig& rig);

} // namespace dwe::animation::chibi
