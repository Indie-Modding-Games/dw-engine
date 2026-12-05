#pragma once

#include <AssetsPartnerClips.hpp>
#include <ModelData.hpp>

#include "synthesis/SynthesisSkeleton.hpp"

namespace dwe::animation::synthesis {

// A clip of the donor moved onto the target's skeleton: each mapped joint turns as the donor's
// joint turns from its rest pose, in model space.
[[nodiscard]] assets::AnimationClip retarget(const Skeleton& target, const Skeleton& donor,
                                             const assets::PartnerClipRecipe& recipe,
                                             const assets::AnimationClip& donorClip);

} // namespace dwe::animation::synthesis
