#include <FigureActing.hpp>

#include <algorithm>
#include <random>
#include <utility>
#include <vector>

#include "acting/Breath.hpp"
#include "acting/Feet.hpp"
#include "acting/Motion.hpp"
#include "acting/Skeleton.hpp"
#include "acting/SoftClips.hpp"
#include "acting/Springs.hpp"
#include "acting/Wishes.hpp"
#include "player/SkinPose.hpp"

namespace dwe::animation {

using acting::PlayedNote;
using acting::Pose;

namespace {

// A step longer than this (a stall) is cut: no spring survives it.
constexpr double LongestStep = 0.05;
constexpr double LieInSeconds = 0.3;
constexpr double LieOutSeconds = 0.4;
// Kept after a jump lands, for the give in the knees.
constexpr double HopSeconds = 1.6;

Pose restOf(const assets::ModelData& model, const acting::SoftClip* idle) {
  Pose rest(model.nodes.size());
  for (std::size_t i = 0; i < rest.size(); ++i) {
    rest[i] = model.nodes[i].rest;
  }
  if (idle != nullptr) {
    idle->sample(acting::RestSecond, rest);
  }
  return rest;
}

struct Nudge {
  acting::Follower<glm::vec3> follow{1.6, 1.0};
  glm::vec3 to{0.0F};
};

// How much the feet carry the figure: nothing while it lies.
float heldBy(const std::vector<PlayedNote>& notes, double now) {
  float lying = 0.0F;
  for (const PlayedNote& each : notes) {
    if (each.note.kind == ActingKind::Lie) {
      const double since = now - each.note.at;
      lying = std::max(lying, acting::ease(since / LieInSeconds) *
                                  acting::ease((each.note.seconds - since) / LieOutSeconds));
    }
  }
  return 1.0F - lying;
}

// The lids of the notes over those of a blink.
Eyelids lidsOf(const std::vector<PlayedNote>& notes, double now, Eyelids lids) {
  for (const PlayedNote& each : notes) {
    const ActingNote& note = each.note;
    if (note.kind == ActingKind::Eyes && now >= note.at && now < note.at + note.seconds) {
      lids = std::max(lids, note.amount.x >= 1.0F ? Eyelids::Closed : Eyelids::Half);
    }
  }
  return lids;
}

// A model without skin still has a size.
float heightOf(const FigureActing::Shape& shape) {
  return std::max(shape.height(), 1.0F);
}

FigureActing::Shape measure(const acting::Skeleton& skeleton, const Pose& rest,
                            std::vector<acting::JointPlace>& places) {
  skeleton.place(rest, places);
  const auto [low, high] = skeleton.box(places);
  return {.low = low, .high = high};
}

} // namespace

struct FigureActing::Parts {
  Parts(const assets::ModelData& data, const ActingBody& body, std::uint32_t seed)
      : model(&data), skeleton(data), clips(data), rest(restOf(data, clips.find(body.idleClip))),
        places(skeleton.size()), random(seed), hips(skeleton.bone(1).value_or(0)),
        shape(measure(skeleton, rest, places)),
        breath(clips.find(body.idleClip), body.idleSpeed, rest),
        wishes(skeleton, body, heightOf(shape), hips), springs(skeleton, body, rest),
        feet(skeleton, body, rest, heightOf(shape), hips), pose(rest), skin(data) {
    if (!body.head.empty()) {
      head = places[skeleton.bone(body.head.front().joint).value_or(0)].position;
    }
  }

  void playClips();

  const assets::ModelData* model;
  acting::Skeleton skeleton;
  acting::SoftClips clips;
  Pose rest;
  std::vector<acting::JointPlace> places;
  std::mt19937 random;
  std::uint32_t hips;
  Shape shape;
  glm::vec3 head{0.0F};
  acting::Breath breath;
  acting::Wishes wishes;
  acting::Springs springs;
  acting::Feet feet;
  Pose pose;
  SkinPose skin;
  std::vector<PlayedNote> notes;
  double now = 0.0;
  Eyelids eyes = Eyelids::Open;
  Nudge within;
};

void FigureActing::Parts::playClips() {
  Pose played = rest;
  for (const PlayedNote& each : notes) {
    const ActingNote& note = each.note;
    if (note.kind != ActingKind::Clip) {
      continue;
    }
    const double since = now - note.at;
    const double fresh = now - std::max(note.at, each.told);
    const float weight =
        note.clip.weight * acting::ease(fresh / static_cast<double>(note.clip.fadeIn)) *
        acting::ease((note.seconds - since) / static_cast<double>(note.clip.fadeOut));
    const acting::SoftClip* clip = weight > 1e-4F ? clips.find(note.clip.id) : nullptr;
    if (clip == nullptr) {
      continue;
    }
    const double at = note.clip.from + (since * note.clip.speed);
    clip->sample(
        note.clip.to < 0.0F || clip->repeats ? at : std::min(at, static_cast<double>(note.clip.to)),
        played);
    for (const std::uint32_t root : {0U, hips}) {
      played[root].translation =
          rest[root].translation +
          ((played[root].translation - rest[root].translation) * note.clip.travel);
    }
    acting::mixPose(pose, played, weight, each.only);
  }
}

FigureActing::FigureActing(const assets::ModelData& model, const ActingBody& body,
                           std::uint32_t seed)
    : parts_(std::make_unique<Parts>(model, body, seed)) {
  update(0.0);
}
FigureActing::FigureActing(FigureActing&&) noexcept = default;
FigureActing& FigureActing::operator=(FigureActing&&) noexcept = default;
FigureActing::~FigureActing() = default;

double FigureActing::now() const {
  return parts_->now;
}

double FigureActing::lengthOf(const ActingNote& note) {
  if (note.kind == ActingKind::Hop) {
    return HopSeconds;
  }
  if (note.kind != ActingKind::Clip || note.seconds > 0.0) {
    return note.seconds;
  }
  const acting::SoftClip* clip = parts_->clips.find(note.clip.id);
  if (clip == nullptr) {
    return 0.0;
  }
  const double end = note.clip.to < 0.0F ? clip->seconds : static_cast<double>(note.clip.to);
  return std::max(end - note.clip.from, 0.0) / std::max(static_cast<double>(note.clip.speed), 0.01);
}

void FigureActing::add(const ActingNote& note) {
  PlayedNote played{.note = note, .told = parts_->now, .only = {}};
  played.note.seconds = lengthOf(note);
  if (played.note.seconds <= 0.0) {
    return;
  }
  for (const std::uint32_t joint : note.clip.joints) {
    if (const auto node = parts_->skeleton.bone(joint)) {
      const std::vector<bool> under = parts_->skeleton.under(*node);
      played.only.resize(under.size(), false);
      std::ranges::transform(under, played.only, played.only.begin(), std::logical_or<>{});
    }
  }
  parts_->notes.push_back(std::move(played));
}

void FigureActing::settle(double at) {
  std::erase_if(parts_->notes,
                [at](const PlayedNote& each) { return each.note.idle && each.note.at >= at; });
  for (PlayedNote& each : parts_->notes) {
    if (each.note.idle && each.note.kind != ActingKind::Hop) {
      const double left = each.note.kind == ActingKind::Clip ? each.note.clip.fadeOut : 0.0;
      each.note.seconds = std::min(each.note.seconds, at - each.note.at + left);
    }
  }
}

void FigureActing::calm(double at) {
  for (PlayedNote& each : parts_->notes) {
    each.note.idle = true;
  }
  settle(at);
}

void FigureActing::keepWithin(const glm::vec3& push) {
  parts_->within.to = push;
}

void FigureActing::update(double seconds) {
  Parts& parts = *parts_;
  seconds = std::clamp(seconds, 0.0, LongestStep);
  parts.now += seconds;
  std::erase_if(parts.notes, [&parts](const PlayedNote& each) {
    return parts.now > each.note.at + each.note.seconds;
  });
  parts.breath.breathe(parts.pose, seconds, parts.random);
  parts.playClips();
  parts.wishes.follow(parts.pose, parts.notes, parts.now, seconds, parts.random);
  parts.springs.swing(parts.pose, seconds);
  parts.feet.stand(parts.pose, seconds, parts.wishes.inAir(), heldBy(parts.notes, parts.now));
  parts.skeleton.place(parts.pose, parts.places);
  parts.pose[parts.hips].translation += parts.within.follow.follow(parts.within.to, seconds);
  parts.eyes = lidsOf(parts.notes, parts.now, parts.breath.blink(parts.now, parts.random));
  std::ranges::copy(parts.pose, parts.skin.nodes().begin());
  parts.skin.updateJoints(*parts.model);
}

std::span<const glm::mat4> FigureActing::joints() const {
  return parts_->skin.joints();
}

Eyelids FigureActing::eyelids() const {
  return parts_->eyes;
}

FigureActing::Shape FigureActing::rest() const {
  return parts_->shape;
}

glm::vec3 FigureActing::headAtRest() const {
  return parts_->head;
}

void FigureActing::skinPoints(std::vector<glm::vec3>& out) const {
  out.clear();
  for (std::uint32_t node = 0; node < parts_->skeleton.size(); ++node) {
    const acting::JointPlace& place = parts_->places[node];
    for (const glm::vec3 point : parts_->skeleton.skin(node).points) {
      out.push_back(place.position + (place.rotation * point));
    }
  }
}

} // namespace dwe::animation
