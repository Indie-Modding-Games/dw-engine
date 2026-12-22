#include <AnimationPlayer.hpp>
#include <ModelData.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "actors/ClipFade.hpp"

using dwe::app::ClipFade;
using dwe::app::clipFadeSeconds;
using dwe::app::FadeStep;
using dwe::app::FieldClipFadeSeconds;
using dwe::app::HitClipFadeSeconds;
using dwe::app::StanceClipFadeSeconds;
using dwe::app::TechniqueClipFadeSeconds;

namespace {

constexpr float FadeFrame = 1.0F / 60.0F;
constexpr std::uint32_t LowClip = 0;
constexpr std::uint32_t HighClip = 2;
constexpr std::uint32_t FarClip = 3;
constexpr std::uint32_t FrontHit = 40;
constexpr std::uint32_t BackHit = 41;
constexpr std::uint32_t Technique = 46;

// One joint that each clip holds still at a height of its own. Made-up clips.
dwe::assets::ModelData stillClips() {
  dwe::assets::ModelData model;
  model.nodes = {{.name = "bone_00", .parent = std::nullopt, .rest = {}}};
  model.nodeOrder = {0};
  const auto still = [&model](std::uint32_t id, float height) {
    dwe::assets::AnimationClip clip;
    clip.id = id;
    clip.duration = 1.0F;
    clip.repeat = dwe::assets::ClipRepeat{.start = 0.0F, .end = 1.0F, .gap = 0.0F};
    const std::vector<glm::vec4> values(2, glm::vec4{0.0F, height, 0.0F, 0.0F});
    clip.channels.push_back(
        {.path = dwe::assets::ChannelPath::Translation, .times = {0.0F, 1.0F}, .values = values});
    model.clips.push_back(clip);
  };
  still(LowClip, 0.0F);
  still(HighClip, 100.0F);
  still(FarClip, 1000.0F);
  still(FrontHit, 100.0F);
  still(BackHit, 100.0F);
  still(Technique, 100.0F);
  return model;
}

// A character drawn frame after frame.
struct DrawnFigure {
  dwe::assets::ModelData model = stillClips();
  dwe::animation::AnimationPlayer player{model};
  ClipFade fade;
  FadeStep step;

  explicit DrawnFigure(bool fighter = false) {
    step.fighter = fighter;
    play(LowClip);
    draw();
  }
  void play(std::uint32_t clip) { REQUIRE(player.play(clip)); }
  // Draws the next frame and gives the height the joint is drawn at.
  float draw(float seconds = FadeFrame) {
    static_cast<void>(player.advance(seconds));
    ++step.frame;
    step.seconds = seconds;
    fade.follow(model, player, {.time = player.time(), .nodes = player.pose()}, step);
    step.cut = false;
    const std::span pose = fade.draws(player) ? fade.body().nodes() : player.pose();
    return pose.front().translation.y;
  }
};

} // namespace

TEST_CASE("a clip that starts is drawn from the pose on screen to its own over the fade") {
  DrawnFigure figure;
  CHECK_FALSE(figure.fade.draws(figure.player));
  figure.play(HighClip);
  float last = 0.0F;
  const float step = 100.0F * FadeFrame / FieldClipFadeSeconds;
  for (float elapsed = FadeFrame; elapsed < FieldClipFadeSeconds; elapsed += FadeFrame) {
    const float height = figure.draw();
    CHECK(height == doctest::Approx(last + step));
    last = height;
    // The player, which the logic reads, is on the new clip's pose from its first frame.
    CHECK(figure.player.pose().front().translation.y == doctest::Approx(100.0F));
  }
  CHECK(figure.draw() == doctest::Approx(100.0F));
  CHECK_FALSE(figure.fade.draws(figure.player));
}

TEST_CASE("a clip changed in the middle of a fade starts from the blended pose on screen") {
  DrawnFigure figure;
  figure.play(HighClip);
  static_cast<void>(figure.draw());
  const float shown = figure.draw();
  REQUIRE(shown > 0.0F);
  REQUIRE(shown < 100.0F);
  figure.play(FarClip);
  CHECK(figure.draw() ==
        doctest::Approx(shown + ((1000.0F - shown) * FadeFrame / FieldClipFadeSeconds)));
}

TEST_CASE("a paused fade waits") {
  DrawnFigure figure;
  figure.play(HighClip);
  const float shown = figure.draw();
  CHECK(figure.draw(0.0F) == doctest::Approx(shown));
  CHECK(figure.draw(0.0F) == doctest::Approx(shown));
  CHECK(figure.draw() > shown);
}

TEST_CASE("the fade's length goes by the clip that starts, with none into a hit") {
  CHECK(clipFadeSeconds(LowClip, false) == doctest::Approx(FieldClipFadeSeconds));
  CHECK(clipFadeSeconds(LowClip, true) == doctest::Approx(StanceClipFadeSeconds));
  CHECK(clipFadeSeconds(std::nullopt, true) == doctest::Approx(StanceClipFadeSeconds));
  CHECK(clipFadeSeconds(Technique, true) == doctest::Approx(TechniqueClipFadeSeconds));
  // No more than a frame of the original, so that the blow lands sharp.
  CHECK(HitClipFadeSeconds <= 0.05F);
  for (const std::uint32_t hit : std::array{FrontHit, BackHit}) {
    CHECK(clipFadeSeconds(hit, true) == doctest::Approx(HitClipFadeSeconds));
    CHECK(clipFadeSeconds(hit, false) == doctest::Approx(HitClipFadeSeconds));
    DrawnFigure figure{true};
    figure.play(hit);
    CHECK(figure.draw() == doctest::Approx(100.0F));
  }
}

TEST_CASE("a hit in the middle of a fade is drawn at once, and the clip after it fades") {
  DrawnFigure figure{true};
  figure.play(FarClip);
  static_cast<void>(figure.draw());
  figure.play(FrontHit);
  CHECK(figure.draw() == doctest::Approx(100.0F));
  figure.play(LowClip);
  const float height = figure.draw();
  CHECK(height > 0.0F);
  CHECK(height < 100.0F);
}

TEST_CASE("with smooth motion off clips switch at once, and a fade under way is dropped") {
  DrawnFigure figure;
  figure.step.smooth = false;
  figure.play(HighClip);
  CHECK(figure.draw() == doctest::Approx(100.0F));
  figure.step.smooth = true;
  static_cast<void>(figure.draw());
  figure.play(LowClip);
  CHECK(figure.draw() > 0.0F);
  figure.step.smooth = false;
  CHECK(figure.draw() == doctest::Approx(0.0F));
}

TEST_CASE("nothing fades across a teleport, a scene cut or a time off screen") {
  DrawnFigure figure;
  figure.play(HighClip);
  SUBCASE("a teleport") {
    figure.step.place.x += ClipFade::JumpDistance + (ClipFade::FastestMove * FadeFrame) + 1.0F;
  }
  SUBCASE("a scene cut") {
    figure.step.cut = true;
  }
  SUBCASE("frames it was not drawn in") {
    figure.step.frame += 5;
  }
  CHECK(figure.draw() == doctest::Approx(100.0F));
}

TEST_CASE("a teleport in the middle of a fade ends it, a run does not") {
  DrawnFigure figure;
  figure.play(HighClip);
  static_cast<void>(figure.draw());
  figure.step.place.x += 1000.0F * FadeFrame;
  CHECK(figure.draw() < 100.0F);
  figure.step.place.x += 5000.0F;
  CHECK(figure.draw() == doctest::Approx(100.0F));
}

TEST_CASE("a clip started over fades back to its start") {
  DrawnFigure figure;
  dwe::assets::AnimationClip& clip = figure.model.clips.front();
  clip.channels.front().values = {{0, 0, 0, 0}, {0, 600, 0, 0}};
  for (int frame = 0; frame < 29; ++frame) {
    static_cast<void>(figure.draw());
  }
  const float before = figure.draw();
  figure.play(LowClip);
  const float after = figure.draw();
  CHECK(after < before);
  CHECK(after > before * 0.5F);
}
