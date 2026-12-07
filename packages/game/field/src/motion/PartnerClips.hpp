#pragma once

#include <ClipMotion.hpp>
#include <FieldRules.hpp>
#include <SceneComponents.hpp>

#include <cstdint>

namespace dwe::game::field {

// The partner's clips without its model's: it stands a second at a time, and walks and runs
// straight ahead at its rules' speeds, a step a frame.
assets::ClipMotions defaultPartnerClips(const MoverRules& mover, float frameSeconds);

// The partner's walks and run that its model moves no root on go at its rules' speeds.
assets::ClipMotions withPartnerWalkSteps(assets::ClipMotions clips, const MoverRules& mover,
                                         float frameSeconds);

// The motion the field reports for a clip of the partner.
scene::Motion motionOfClip(std::int32_t clip);

} // namespace dwe::game::field
