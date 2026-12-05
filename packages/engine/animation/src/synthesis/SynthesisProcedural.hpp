#pragma once

#include <AssetsPartnerClips.hpp>
#include <ModelData.hpp>

#include <optional>

#include "synthesis/SynthesisSkeleton.hpp"

namespace dwe::animation::synthesis {

// A clip timed like the donor's whose body moves by a motion: the model's own idle with the
// motion added on its bone groups.
[[nodiscard]] assets::AnimationClip procedural(const Skeleton& target,
                                               const assets::PartnerClipRecipe& recipe,
                                               const assets::BoneGroups& groups,
                                               const assets::MotionRecipe& motion,
                                               const assets::AnimationClip& donorClip,
                                               const std::optional<assets::AnimationClip>& idle);

} // namespace dwe::animation::synthesis
