#pragma once

#include <CharacterModel.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <vector>

namespace dwe::app {

// The clips a partner plays instead of the field animations its model lacks (models/partner.yaml),
// by the missing clip's id: the nearest one it has. The tired walk and the run play the walk; the
// hurt, hungry, toilet, sleepy and tired gestures the tired idle; any other, or one whose nearest
// is missing too, the idle. Every partner form of the original has them all. Nothing when the model
// has no idle either.
[[nodiscard]] std::map<std::uint32_t, std::uint32_t>
partnerClipFallbacks(const assets::CharacterModel& character,
                     const std::function<bool(std::uint32_t)>& hasClip);

// A clip the game asks a partner for in its care, gym, death, evolution and battle scenes, and the
// one an added species' model plays instead when it lacks it: the first of `nearest` it has, else
// its idle; `once` when the original's clip ends, so the copy plays one pass.
struct SceneClipStandIn {
  std::uint32_t clip = 0;
  std::vector<std::uint32_t> nearest;
  bool once = false;
};

// Every such clip (apps/docs/modding/new-species.md), in id order.
[[nodiscard]] const std::vector<SceneClipStandIn>& sceneClipStandIns();

// Gives an added species' model (one a pack or an installed species brings, with only the five
// clips its contract asks for) a copy of the nearest clip it has for each scene clip it lacks. The
// ids added, in order.
std::vector<std::uint32_t> addSceneClipStandIns(assets::ModelData& model);

// Marks on each stand-in copy the sounds the original's clip of that id plays
// (apps/docs/modding/species.md#sounds) that the copy does not play yet, on its first tick: a copy
// standing in for the happy gesture says happy, as the species' own clip would.
void markStandInSounds(assets::ModelData& model, std::span<const std::uint32_t> standIns);

} // namespace dwe::app
