#include "actors/ClipFade.hpp"

#include <Field.hpp>
#include <FieldActor.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>

#include "battle/BattleGlide.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// anim.c's ids: the hits from the front and from behind, and the first technique's.
constexpr std::uint32_t FrontHitClip = 40;
constexpr std::uint32_t BackHitClip = 41;
constexpr std::uint32_t FirstTechniqueFadeClip = 46;

} // namespace

float clipFadeSeconds(std::optional<std::uint32_t> clip, bool fighter) {
  if (clip == FrontHitClip || clip == BackHitClip) {
    return HitClipFadeSeconds;
  }
  if (!fighter) {
    return FieldClipFadeSeconds;
  }
  return clip && *clip >= FirstTechniqueFadeClip ? TechniqueClipFadeSeconds : StanceClipFadeSeconds;
}

bool ClipFade::jumped(const FadeStep& step) const {
  const float limit = step.fighter
                          ? PoseGlide::JumpDistance
                          : JumpDistance + (FastestMove * static_cast<float>(step.seconds));
  return glm::distance(step.place, place_) > limit;
}

void ClipFade::follow(const assets::ModelData& model, const animation::AnimationPlayer& player,
                      const DrawnClip& drawn, const FadeStep& step) {
  if (!step.smooth) {
    *this = {};
    return;
  }
  if (!body_) {
    body_.emplace(model);
  }
  const bool seen = clip_ != nullptr && step.frame == frame_ + 1 && !step.cut && !jumped(step);
  const bool starts = player.clip() != clip_ || player.time() < clipTime_;
  if (!seen) {
    fade_ = {};
  } else if (starts && player.clip() != nullptr) {
    fade_.begin(clipFadeSeconds(player.clip()->id, step.fighter), body_->nodes());
  }
  fade_.advance(static_cast<float>(step.seconds + step.ahead - ahead_));
  clip_ = player.clip();
  clipTime_ = player.time();
  ahead_ = step.ahead;
  place_ = step.place;
  frame_ = step.frame;
  if (!fade_.running() || clip_ == nullptr) {
    std::ranges::copy(drawn.nodes, body_->nodes().begin());
    return;
  }
  fade_.sample(model, *clip_, drawn.time, body_->nodes());
  body_->updateJoints(model);
}

void fadeActorClip(const FieldCore& core, FieldActor& actor, double seconds) {
  // A scene's clip over a fighter (the victory pose) moves the player alone.
  const bool tweened = actor.fighter && actor.clipTween.follows(*actor.player);
  actor.clipFade.follow(
      *actor.model, *actor.player,
      tweened ? DrawnClip{.time = actor.clipTween.timeAt(core.frame.drawAlpha),
                          .nodes = actor.clipTween.nodes()}
              : DrawnClip{.time = actor.player->time(), .nodes = actor.player->pose()},
      {.seconds = tweened ? core.frame.fighterSeconds : seconds,
       .ahead = tweened ? core.frame.drawAhead.value_or(0.0) : 0.0,
       .place = core.world.registry().get<scene::Transform>(actor.entity).position,
       .frame = core.frame.number,
       .cut = core.frame.cut,
       .fighter = actor.fighter.has_value(),
       .smooth = core.field->actors().timing().smoothMotion()});
}

} // namespace dwe::app
