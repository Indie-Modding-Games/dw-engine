#include <FigureActing.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace dwe;
using animation::ActingKind;
using animation::ActingNote;

namespace {

constexpr double Frame = 1.0 / 60.0;

// A body of boxes: hips, back, head and tail, and two legs of three joints.
struct Body {
  Body() {
    node("bone_00", {}, {0, 0, 0});
    node("bone_01", 0, {0, 100, 0});
    node("bone_02", 1, {0, 40, 0});
    node("bone_03", 2, {0, 40, 0});
    node("bone_04", 1, {0, 0, -20});
    for (const float side : {-20.0F, 20.0F}) {
      const auto hip = static_cast<std::uint32_t>(model.nodes.size());
      node(hip == 5 ? "bone_05" : "bone_08", 1, {side, 0, 0});
      node(hip == 5 ? "bone_06" : "bone_09", hip, {0, -48, 6});
      node(hip == 5 ? "bone_07" : "bone_10", hip + 1, {0, -48, -6});
    }
    box(3, {0, 10, 0}, 10);
    box(4, {0, 0, -30}, 4);
    box(7, {0, 0, 5}, 4);
    box(10, {0, 0, 5}, 4);
    model.skin.emplace();
    for (std::uint32_t i = 0; i < model.nodes.size(); ++i) {
      model.skin->joints.push_back(i);
      model.skin->inverseBindMatrices.push_back(glm::translate(glm::mat4{1.0F}, -places[i]));
    }
    acting = {.idleClip = 0,
              .idleSpeed = 0.5F,
              .quickness = 1.7F,
              .head = {{.joint = 3}},
              .spine = {{.joint = 2}},
              .legs = {{5, 6, 7}, {8, 9, 10}},
              .loose = {{.joint = 4, .hertz = 3.0F, .damping = 0.4F, .push = 0.4F}}};
  }

  void node(std::string name, std::optional<std::uint32_t> parent, glm::vec3 at) {
    assets::ModelNode made{.name = std::move(name), .parent = parent, .rest = {}};
    made.rest.translation = at;
    model.nodeOrder.push_back(static_cast<std::uint32_t>(model.nodes.size()));
    model.nodes.push_back(std::move(made));
    places.push_back(at + (parent ? places[*parent] : glm::vec3{0.0F}));
  }
  void box(std::uint32_t joint, glm::vec3 middle, float half) {
    assets::ModelPrimitive& skin =
        model.primitives.empty() ? model.primitives.emplace_back() : model.primitives.front();
    for (int corner = 0; corner < 8; ++corner) {
      assets::ModelVertex vertex;
      vertex.position =
          places[joint] + middle +
          glm::vec3{(corner & 1) != 0 ? half : -half, (corner & 2) != 0 ? half : -half,
                    (corner & 4) != 0 ? half : -half};
      vertex.joints[0] = static_cast<std::uint16_t>(joint);
      skin.vertices.push_back(vertex);
    }
  }
  // A clip that turns the back and carries the hips aside, two seconds long.
  void swayClip(std::uint32_t id) {
    assets::AnimationClip clip;
    clip.id = id;
    clip.duration = 2.0F;
    const float half = std::sqrt(0.5F);
    clip.channels.push_back({.node = 2,
                             .path = assets::ChannelPath::Rotation,
                             .times = {0.0F, 1.0F, 2.0F},
                             .values = {{0, 0, 0, 1}, {0, half, 0, half}, {0, 0, 0, 1}}});
    clip.channels.push_back({.node = 1,
                             .path = assets::ChannelPath::Translation,
                             .times = {0.0F, 1.0F, 2.0F},
                             .values = {{0, 100, 0, 0}, {40, 100, 0, 0}, {0, 100, 0, 0}}});
    model.clips.push_back(std::move(clip));
  }

  assets::ModelData model;
  std::vector<glm::vec3> places;
  animation::ActingBody acting;
};

glm::vec3 placeOf(const animation::FigureActing& figure, const Body& body, std::size_t node) {
  return glm::vec3{figure.joints()[node] * glm::vec4{body.places[node], 1.0F}};
}

float lowest(const animation::FigureActing& figure) {
  std::vector<glm::vec3> points;
  figure.skinPoints(points);
  return std::ranges::min_element(points, {}, &glm::vec3::y)->y;
}

} // namespace

TEST_CASE("the feet of a figure stay where they stand while its body leans and looks") {
  const Body body;
  animation::FigureActing figure{body.model, body.acting, 1};
  const glm::vec3 left = placeOf(figure, body, 7);
  figure.add({.kind = ActingKind::Lean, .at = 0.2, .seconds = 1.0, .amount = {14, 8, 0}});
  figure.add({.kind = ActingKind::Look, .at = 0.2, .seconds = 1.0, .amount = {20, 40, 0}});
  figure.add({.kind = ActingKind::Sink, .at = 0.2, .seconds = 1.0, .amount = {-0.05F, 0, 0}});
  float slid = 0.0F;
  float turned = 0.0F;
  for (int i = 0; i < 120; ++i) {
    figure.update(Frame);
    slid = std::max(slid, glm::distance(placeOf(figure, body, 7), left));
    turned = std::max(turned, std::abs(figure.joints()[3][2].x));
  }
  CHECK(slid < 2.0F);
  CHECK(turned > 0.3F);
}

TEST_CASE("nothing a figure does makes a joint jump, not even a note told late") {
  Body body;
  body.swayClip(7);
  animation::FigureActing figure{body.model, body.acting, 2};
  float fastest = 0.0F;
  std::vector<glm::vec3> before;
  for (int i = 0; i < 240; ++i) {
    if (i == 60) {
      ActingNote late{.kind = ActingKind::Clip, .at = figure.now() - 0.6, .seconds = 0.0};
      late.clip = {.id = 7, .travel = {1, 1, 1}};
      figure.add(late);
      figure.add({.kind = ActingKind::Lean, .at = figure.now(), .amount = {-15, 10, 6}});
    }
    figure.update(Frame);
    std::vector<glm::vec3> now;
    figure.skinPoints(now);
    for (std::size_t p = 0; p < before.size(); ++p) {
      fastest = std::max(fastest, glm::distance(before[p], now[p]));
    }
    before = std::move(now);
  }
  CHECK(fastest > 0.5F);
  CHECK(fastest < 12.0F);
}

TEST_CASE("a jump leaves the ground and comes back to it") {
  const Body body;
  animation::FigureActing figure{body.model, body.acting, 3};
  const float ground = figure.rest().low.y;
  figure.add({.kind = ActingKind::Hop, .at = 0.3, .amount = {0.2F, 0, 0}});
  float highest = 0.0F;
  for (int i = 0; i < 120; ++i) {
    figure.update(Frame);
    highest = std::max(highest, lowest(figure) - ground);
  }
  CHECK(highest > 0.1F * (figure.rest().high.y - ground));
  CHECK(std::abs(lowest(figure) - ground) < 1.0F);
}

TEST_CASE("a loose joint trails behind the body, within its limit, and settles") {
  Body body;
  body.swayClip(7);
  animation::FigureActing figure{body.model, body.acting, 4};
  ActingNote sway{.kind = ActingKind::Clip, .at = 0.1, .seconds = 0.0};
  sway.clip = {.id = 7, .travel = {1, 1, 1}};
  figure.add(sway);
  float swung = 0.0F;
  for (int i = 0; i < 300; ++i) {
    figure.update(Frame);
    if (i < 130) {
      swung = std::max(swung, std::abs(figure.joints()[4][2].x));
    }
  }
  CHECK(swung > 0.01F);
  CHECK(swung < std::sin(glm::radians(25.0F)));
  CHECK(std::abs(figure.joints()[4][2].x) < 0.02F);
}

TEST_CASE("a loose joint rests turned by its bend") {
  Body body;
  body.acting.loose.front().bend = {0, 0, 30};
  animation::FigureActing figure{body.model, body.acting, 4};
  const float before = std::abs(figure.joints()[4][0].y);
  for (int i = 0; i < 120; ++i) {
    figure.update(Frame);
  }
  CHECK(std::abs(figure.joints()[4][0].y) == doctest::Approx(0.5F).epsilon(0.1));
  CHECK(before < 0.6F);
}

TEST_CASE("what happens in the duel ends the gestures of rest, softly, and only those") {
  Body body;
  body.swayClip(7);
  animation::FigureActing figure{body.model, body.acting, 5};
  ActingNote idle{.kind = ActingKind::Look, .at = 0.0, .seconds = 9.0, .amount = {0, 40, 0}};
  idle.idle = true;
  figure.add(idle);
  for (int i = 0; i < 60; ++i) {
    figure.update(Frame);
  }
  const float looking = figure.joints()[3][2].x;
  CHECK(looking > 0.4F);
  figure.settle(figure.now());
  figure.update(Frame);
  CHECK(figure.joints()[3][2].x > looking * 0.9F);
  for (int i = 0; i < 90; ++i) {
    figure.update(Frame);
  }
  CHECK(std::abs(figure.joints()[3][2].x) < 0.15F);
}

TEST_CASE("a figure without the clips it is asked for still stands and blinks") {
  Body body;
  body.model.clips.clear();
  animation::FigureActing figure{body.model, body.acting, 6};
  ActingNote missing{.kind = ActingKind::Clip, .at = 0.0, .seconds = 0.0};
  missing.clip.id = 99;
  CHECK(figure.lengthOf(missing) == 0.0);
  figure.add(missing);
  bool closed = false;
  for (int i = 0; i < 400; ++i) {
    figure.update(Frame);
    closed = closed || figure.eyelids() == animation::Eyelids::Closed;
  }
  CHECK(closed);
  CHECK(std::isfinite(lowest(figure)));
}
