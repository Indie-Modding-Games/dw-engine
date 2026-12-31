#pragma once

#include <CoreMath.hpp>
#include <DrawnClips.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace dwe::app {

struct FieldActor;
struct FieldCore;

// The clips a character is drawn with in place of its model's (dw-extractor: polish), which are as
// long but take the root and the joints other ways. Only smooth motion's drawing asks for them:
// what a fight or a script decides reads the player and the model.
class SmoothClips {
public:
  // Takes the drawn clips the model has too; one that does not go with it is left out.
  void add(const assets::ModelData& model, const polish::DrawnClip& drawn);
  // The clip to draw instead of `clip`, if there is one. A character `carried` by the clip's own
  // root steps leans out of them as the drawn root does, back in place by the end.
  [[nodiscard]] const assets::AnimationClip* of(const assets::AnimationClip& clip,
                                                bool carried) const;

private:
  struct Drawn {
    assets::AnimationClip placed;
    assets::AnimationClip carried;
  };
  std::map<std::uint32_t, Drawn> clips_;
};

// How far a clip's drawn root goes from the one its rules follow, from its first tick to its last
// or round its repeat, at every drawn frame. All zero when it goes too far to come back unseen.
[[nodiscard]] std::vector<glm::vec3> rootLean(const assets::ModelData& model,
                                              const assets::AnimationClip& clip,
                                              const assets::AnimationClip& drawn);

// The drawn clips of an actor of the base pack; none without the pack or for any other model.
[[nodiscard]] std::shared_ptr<const SmoothClips> smoothClipsOf(const FieldCore& core,
                                                               const FieldActor& actor);

// Whether a script's or a scene's clip takes the actor where its root steps go.
[[nodiscard]] bool carriedByClip(const FieldCore& core, const FieldActor& actor);

} // namespace dwe::app
