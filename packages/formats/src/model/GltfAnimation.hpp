#pragma once

#include <ModelAnimation.hpp>

#include <span>

#include "GltfDocument.hpp"

namespace dwe::formats::model::gltf {

// Adds the channels of one animation. A channel is left out when the bone keeps its default value
// for the whole animation, the default being its node's transform.
void addAnimation(Document& document, const Animation& animation,
                  std::span<const BonePose> defaults);

} // namespace dwe::formats::model::gltf
