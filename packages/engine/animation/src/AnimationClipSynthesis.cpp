#include <AnimationClipSynthesis.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "synthesis/SynthesisProcedural.hpp"
#include "synthesis/SynthesisRetarget.hpp"
#include "synthesis/SynthesisSkeleton.hpp"

namespace dwe::animation {

using assets::AnimationClip;
using assets::ModelData;
using assets::MotionRecipe;
using assets::PartnerClipMode;
using assets::PartnerClipRecipe;
using synthesis::checkRecipe;
using synthesis::effectJointsOf;
using synthesis::procedural;
using synthesis::retarget;
using synthesis::Skeleton;
using synthesis::skeletonOf;

core::Result<PartnerClipsMade> addPartnerClips(ModelData& model, const ModelData& donor,
                                               const assets::PartnerClipBook& book,
                                               const PartnerClipRecipe& recipe) {
  if (!model.skin || !donor.skin) {
    return core::fail("a model without a skin gets no partner clips");
  }
  const Skeleton target = skeletonOf(model, *model.skin);
  const Skeleton from = skeletonOf(donor, *donor.skin);
  if (auto checked = checkRecipe(target, from, recipe); !checked) {
    return std::unexpected{checked.error()};
  }
  std::vector<std::uint32_t> wanted = book.clips;
  for (const AnimationClip& clip : donor.clips) {
    if (!recipe.keepAll && clip.id && *clip.id >= book.firstTechnique) {
      wanted.push_back(*clip.id);
    }
  }
  std::ranges::sort(wanted);
  const auto [first, last] = std::ranges::unique(wanted);
  wanted.erase(first, last);

  std::optional<AnimationClip> idle;
  if (const AnimationClip* own = model.findClip(std::uint32_t{0})) {
    idle = *own;
  }
  PartnerClipsMade out;
  std::vector<AnimationClip> made;
  for (const std::uint32_t id : wanted) {
    if (model.findClip(id) != nullptr &&
        (recipe.keepAll || std::ranges::contains(recipe.keep, id))) {
      continue;
    }
    const AnimationClip* donorClip = donor.findClip(id);
    if (donorClip == nullptr) {
      out.unmade.push_back(id);
      continue;
    }
    if (recipe.mode == PartnerClipMode::Retarget) {
      made.push_back(retarget(target, from, recipe, *donorClip));
    } else if (const std::optional<MotionRecipe> motion = book.motionOf(recipe, id);
               motion && recipe.groups) {
      made.push_back(procedural(target, recipe, *recipe.groups, *motion, *donorClip, idle));
    } else {
      out.unmade.push_back(id);
      continue;
    }
    out.made.push_back(id);
  }
  // The target skeleton points into the model: the clips change only once all are made.
  std::erase_if(model.clips, [&](const AnimationClip& clip) {
    return clip.id && std::ranges::contains(out.made, *clip.id);
  });
  for (AnimationClip& clip : made) {
    model.clips.push_back(std::move(clip));
  }
  if (!recipe.keepAll) {
    out.effectJoints = effectJointsOf(from, recipe);
  }
  return out;
}

core::Result<ModelData>
partnerDonor(const assets::PartnerClipBook& book, const PartnerClipRecipe& recipe,
             const std::function<core::Result<ModelData>(std::string_view)>& modelOf) {
  auto donor = modelOf(recipe.donor);
  if (!donor) {
    return donor;
  }
  const PartnerClipRecipe* own = book.find(recipe.donor);
  if (own == nullptr) {
    return donor;
  }
  if (book.find(own->donor) != nullptr) {
    return core::fail(std::format("the donor {} takes its clips from {}, which has a recipe too",
                                  recipe.donor, own->donor));
  }
  const auto lender = modelOf(own->donor);
  if (!lender) {
    return std::unexpected{lender.error()};
  }
  if (auto made = addPartnerClips(*donor, *lender, book, *own); !made) {
    return std::unexpected{made.error()};
  }
  return donor;
}

} // namespace dwe::animation
