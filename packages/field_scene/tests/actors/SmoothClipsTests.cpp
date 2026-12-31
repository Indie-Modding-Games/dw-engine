#include <AnimationClipSampling.hpp>
#include <DrawnClips.hpp>
#include <ModelData.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "actors/SmoothClips.hpp"

using dwe::app::rootLean;
using dwe::app::SmoothClips;
namespace assets = dwe::assets;
namespace polish = dwe::polish;

namespace {

constexpr std::uint32_t Lunge = 46;
constexpr std::uint32_t Walk = 2;
constexpr float Seconds = 2.0F;

// A root that goes 200 units ahead in two seconds at an even pace; the walk does so round and
// round. Made-up body and clips.
assets::ModelData runner(float height = 500.0F) {
  assets::ModelData model;
  model.primitives.emplace_back().vertices = {{.position = {0, 0, 0}},
                                              {.position = {0, height, 0}}};
  model.nodes = {{.name = "root", .parent = std::nullopt, .rest = {}}};
  model.nodeOrder = {0};
  for (const std::uint32_t id : {Lunge, Walk}) {
    assets::AnimationClip clip;
    clip.id = id;
    clip.duration = Seconds;
    clip.ticksPerSecond = 20;
    clip.tickCount = 41;
    clip.rootMotionNode = 0;
    clip.channels.push_back({.node = 0,
                             .path = assets::ChannelPath::Translation,
                             .times = {0.0F, Seconds},
                             .values = {{0, 0, 0, 0}, {0, 0, 200, 0}}});
    model.clips.push_back(clip);
  }
  model.clips.back().repeat = assets::ClipRepeat{.start = 0.05F, .end = Seconds, .gap = 0.05F};
  return model;
}

// The same clip drawn with a root that is `middle` ahead halfway and at `end` when it ends.
polish::DrawnClip lunging(std::uint32_t id, float middle, float end) {
  return {.id = id,
          .tracks = {{.node = 0,
                      .path = assets::ChannelPath::Translation,
                      .frames = {0, 60, 120},
                      .values = {0, 0, 0, 0, 0, middle, 0, 0, end}}}};
}

float drawnZ(const assets::ModelData& model, const assets::AnimationClip& clip, double seconds) {
  std::vector<assets::NodeTransform> pose(model.nodes.size());
  dwe::animation::sampleClip(model, clip, seconds, pose);
  return pose.front().translation.z;
}

} // namespace

TEST_CASE("a carried body leans out of the rules' steps and is back in place at the end") {
  const assets::ModelData model = runner();
  SmoothClips clips;
  clips.add(model, lunging(Lunge, 160.0F, 230.0F));
  const assets::AnimationClip& own = *model.findClip(Lunge);
  const assets::AnimationClip* carried = clips.of(own, true);
  REQUIRE(carried != nullptr);
  CHECK(drawnZ(model, *carried, 0.0) == doctest::Approx(0.0F));
  // Halfway the rules are 100 ahead and the drawn root 160.
  CHECK(drawnZ(model, *carried, 1.0) == doctest::Approx(60.0F));
  CHECK(drawnZ(model, *carried, Seconds) == doctest::Approx(0.0F));
  // The way back shows no jump: less than 5 units a drawn frame.
  for (double at = 0.0; at < Seconds; at += 1.0 / 60.0) {
    CHECK(std::abs(drawnZ(model, *carried, at + (1.0 / 60.0)) - drawnZ(model, *carried, at)) <
          5.0F);
  }
}

TEST_CASE("a body too short for the way back keeps its own root") {
  const assets::ModelData model = runner(300.0F);
  SmoothClips clips;
  clips.add(model, lunging(Lunge, 160.0F, 230.0F));
  const assets::AnimationClip* carried = clips.of(*model.findClip(Lunge), true);
  REQUIRE(carried != nullptr);
  CHECK(drawnZ(model, *carried, 1.0) == doctest::Approx(0.0F));
}

TEST_CASE("a body the field moves is drawn where it stands") {
  const assets::ModelData model = runner();
  SmoothClips clips;
  clips.add(model, lunging(Lunge, 160.0F, 230.0F));
  const assets::AnimationClip* placed = clips.of(*model.findClip(Lunge), false);
  REQUIRE(placed != nullptr);
  CHECK(drawnZ(model, *placed, 1.0) == doctest::Approx(0.0F));
}

TEST_CASE("a clip that repeats is back in place every round") {
  const assets::ModelData model = runner();
  SmoothClips clips;
  clips.add(model, lunging(Walk, 130.0F, 206.0F));
  const assets::AnimationClip* carried = clips.of(*model.findClip(Walk), true);
  REQUIRE(carried != nullptr);
  CHECK(std::abs(drawnZ(model, *carried, 1.0)) > 20.0F);
  for (const double at : {0.05, 2.0, 2.05, 4.0, 4.05}) {
    CHECK(drawnZ(model, *carried, at) == doctest::Approx(0.0F).epsilon(0.05));
  }
}

TEST_CASE("only the clips the model has too are drawn otherwise") {
  const assets::ModelData model = runner();
  SmoothClips clips;
  clips.add(model, lunging(Walk, 100.0F, 200.0F));
  clips.add(model, lunging(7, 100.0F, 200.0F));
  polish::DrawnClip other = lunging(Lunge, 100.0F, 200.0F);
  other.tracks.front().node = 9;
  clips.add(model, other);
  CHECK(clips.of(*model.findClip(Walk), false) != nullptr);
  CHECK(clips.of(*model.findClip(Lunge), false) == nullptr);
}
