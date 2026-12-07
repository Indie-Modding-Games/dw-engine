#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "ChibiFixtures.hpp"

namespace dwe::animation::fixtures {

using assets::ModelData;

namespace {

// Builds a made-up model, Y up and facing +Z, its bones in the order they are added, each with a
// box (or none) of mesh in model space; the feet's lowest point is on the ground (0).
struct Builder {
  ModelData model;

  std::uint32_t bone(std::optional<std::uint32_t> parent, glm::vec3 at, glm::vec3 boxFrom,
                     glm::vec3 boxTo) {
    const auto index = static_cast<std::uint32_t>(model.nodes.size());
    const glm::vec3 parentAt =
        parent ? glm::vec3{glm::inverse(model.skin->inverseBindMatrices[*parent])[3]}
               : glm::vec3{0.0F};
    model.nodes.push_back({.name = std::format("bone_{:02}", index),
                           .parent = parent,
                           .rest = {.translation = at - parentAt}});
    model.nodeOrder.push_back(index);
    model.skin->joints.push_back(index);
    model.skin->inverseBindMatrices.push_back(glm::translate(glm::mat4{1.0F}, -at));
    if (boxFrom != boxTo) {
      box(index, boxFrom, boxTo);
    }
    return index;
  }

  // Another box of a bone's mesh.
  void box(std::uint32_t index, glm::vec3 boxFrom, glm::vec3 boxTo) {
    dwe::assets::ModelPrimitive& primitive = model.primitives.front();
    for (int corner = 0; corner < 8; ++corner) {
      const glm::vec3 p{(corner & 1) != 0 ? boxTo.x : boxFrom.x,
                        (corner & 2) != 0 ? boxTo.y : boxFrom.y,
                        (corner & 4) != 0 ? boxTo.z : boxFrom.z};
      primitive.vertices.push_back(
          {.position = p, .joints = {static_cast<std::uint16_t>(index), 0, 0, 0}});
    }
  }
};

void addWalk(ModelData& model, float bodyAt, std::uint32_t swingNode, std::uint32_t swingBackNode) {
  // A walk: the body's root bobs 4 units and the thighs swing 20 degrees, 10 ticks a round; the
  // root moves 10 units a tick.
  constexpr float TicksPerSecond = 20.0F;
  dwe::assets::AnimationClip walk;
  walk.name = "anim_02";
  walk.id = 2;
  walk.ticksPerSecond = 20;
  walk.tickCount = 11;
  walk.frameCount = 11;
  walk.duration = 10 / TicksPerSecond;
  walk.loops = {{.firstTick = 0, .lastTick = 10, .count = std::nullopt}};
  walk.endsInLoop = true;
  walk.repeat =
      dwe::assets::ClipRepeat{.start = 0, .end = 10 / TicksPerSecond, .gap = 1 / TicksPerSecond};
  walk.rootMotionNode = 0;
  std::vector<float> times;
  std::vector<glm::vec4> moved;
  std::vector<glm::vec4> bob;
  std::vector<glm::vec4> swing;
  std::vector<glm::vec4> swingBack;
  for (int t = 0; t <= 10; ++t) {
    const float phase = static_cast<float>(t) / 10.0F * 2.0F * 3.14159265F;
    times.push_back(static_cast<float>(t) / TicksPerSecond);
    moved.emplace_back(0, 0, 10 * t, 0);
    bob.emplace_back(0, bodyAt + 4 * std::cos(2 * phase), 0, 0);
    const glm::quat q = glm::angleAxis(glm::radians(20.0F * std::sin(phase)), glm::vec3{1, 0, 0});
    swing.emplace_back(q.x, q.y, q.z, q.w);
    swingBack.emplace_back(-q.x, q.y, q.z, q.w);
  }
  using dwe::assets::ChannelPath;
  walk.channels.push_back(
      {.node = 0, .path = ChannelPath::Translation, .times = times, .values = moved});
  walk.channels.push_back(
      {.node = 1, .path = ChannelPath::Translation, .times = times, .values = bob});
  walk.channels.push_back(
      {.node = swingNode, .path = ChannelPath::Rotation, .times = times, .values = swing});
  walk.channels.push_back(
      {.node = swingBackNode, .path = ChannelPath::Rotation, .times = times, .values = swingBack});
  model.clips.push_back(walk);
}

} // namespace

// pelvis, 3 the chest, 4 the head, 5-7 and 8-10 the arms (upper arm, forearm, hand), 11-13 and
// 14-16 the legs (thigh, shin, foot), each with a box. It walks: the body's root bobs 4 units and
// the thighs swing 20 degrees, 10 ticks a round; the root moves 10 units a tick.
ModelData biped(const Figure& f) {
  Builder b;
  b.model.skin = dwe::assets::ModelSkin{};
  b.model.primitives.emplace_back();
  const glm::vec3 none{0.0F};
  const float hip = f.leg;
  const float waist = hip + (f.torso / 3.0F);
  const float top = hip + f.torso;
  const float bodyAt = hip + (0.2F * f.torso);
  const auto root = b.bone(std::nullopt, {0, 0, 0}, none, none);
  const auto body = b.bone(root, {0, bodyAt, 0}, none, none);
  const auto pelvis = b.bone(body, {0, bodyAt, 0}, {-0.85F * f.half, hip, -f.half / 2},
                             {0.85F * f.half, waist, f.half / 2});
  const auto chest =
      b.bone(body, {0, bodyAt, 0}, {-f.half, waist, -f.half / 2}, {f.half, top, f.half / 2});
  const float headSide = f.head * f.headWidth / 2.0F;
  b.bone(chest, {0, top, 0}, {-headSide, top, -f.head / 2},
         {headSide, top + f.head, f.head * 0.6F});
  for (const float side : {1.0F, -1.0F}) {
    const float in = side * f.half;
    const float out = side * (f.half + (2 * f.limb));
    const float x = side * (f.half + f.limb);
    const float shoulderY = top - (0.07F * f.torso);
    const float elbowY = shoulderY - (0.44F * f.arm);
    const float wristY = shoulderY - (0.81F * f.arm);
    const auto shoulder = b.bone(chest, {x, shoulderY, 0}, {std::min(in, out), elbowY, -f.limb},
                                 {std::max(in, out), shoulderY, f.limb});
    const auto elbow = b.bone(shoulder, {x, elbowY, 0}, {std::min(in, out), wristY, -f.limb},
                              {std::max(in, out), elbowY, f.limb});
    b.bone(elbow, {x, wristY, 0}, {std::min(in, out), shoulderY - f.arm, -1.6F * f.limb},
           {std::max(in, out), wristY, 1.6F * f.limb});
  }
  for (const float side : {1.0F, -1.0F}) {
    const float x = side * f.half / 2;
    const float low = x - f.limb;
    const float high = x + f.limb;
    const float knee = 0.53F * hip;
    const float ankle = 0.12F * hip;
    const auto thigh = b.bone(pelvis, {x, hip, 0}, {std::min(low, high), knee, -f.limb},
                              {std::max(low, high), hip, f.limb});
    const auto shin = b.bone(thigh, {x, knee, 0}, {std::min(low, high), ankle, -f.limb},
                             {std::max(low, high), knee, f.limb});
    b.bone(shin, {x, ankle, 0}, {std::min(low, high) - 2, 0, -0.3F * f.foot},
           {std::max(low, high) + 2, ankle, 0.7F * f.foot});
  }
  addWalk(b.model, bodyAt, 11, 14);
  return b.model;
}

// The first made-up body: an adult's proportions (a head a fifth of its height, long legs).

ModelData madeUpBiped() {
  return biped({});
}

// A tall, thin adult: a head a tenth of its height, long arms and legs.
ModelData tallThinHumanoid() {
  return biped({.leg = 140,
                .torso = 80,
                .head = 26,
                .headWidth = 0.8F,
                .arm = 105,
                .half = 18,
                .limb = 3.5F,
                .foot = 24});
}

// A body drawn chibi from the start, like the original's: a head half its height, a short torso,
// short arms and legs.
ModelData chibiBiped() {
  return biped({.leg = 25,
                .torso = 30,
                .head = 50,
                .headWidth = 0.9F,
                .arm = 28,
                .half = 20,
                .limb = 4,
                .foot = 16});
}

// A made-up body on four legs, facing +Z: bone 0 the entity's root, 1 the body's root, 2 the hind
// trunk and 3 the front one, 4-6 and 7-9 the hind legs, 10-12 and 13-15 the front ones (thigh,
// shin, foot), 16 the neck, 17 the head, 18-19 the tail. Long legs (the hips 150 high, the body
// 100 long), a long neck and a small head.
ModelData longLeggedQuadruped() {
  Builder b;
  b.model.skin = dwe::assets::ModelSkin{};
  b.model.primitives.emplace_back();
  const glm::vec3 none{0.0F};
  constexpr float Leg = 150.0F;
  constexpr float Body = 100.0F;
  constexpr float Girth = 36.0F;
  constexpr float Half = 18.0F;
  constexpr float Limb = 5.0F;
  const auto root = b.bone(std::nullopt, {0, 0, 0}, none, none);
  const auto body = b.bone(root, {0, Leg, 0}, none, none);
  const auto hind = b.bone(body, {0, Leg, 0}, {-Half, Leg - (Girth / 2), -Body / 2},
                           {Half, Leg + (Girth / 2), 0});
  const auto front =
      b.bone(body, {0, Leg, 0}, {-Half, Leg - (Girth / 2), 0}, {Half, Leg + (Girth / 2), Body / 2});
  for (const auto [trunk, z] :
       {std::pair{hind, (-Body / 2) + 12}, std::pair{front, (Body / 2) - 12}}) {
    for (const float side : {1.0F, -1.0F}) {
      const float x = side * (Half - Limb);
      const float hip = Leg - (Girth / 2) + 6;
      const float knee = 0.5F * hip;
      const float ankle = 0.1F * hip;
      const auto thigh =
          b.bone(trunk, {x, hip, z}, {x - Limb, knee, z - Limb}, {x + Limb, hip, z + Limb});
      const auto shin =
          b.bone(thigh, {x, knee, z}, {x - Limb, ankle, z - Limb}, {x + Limb, knee, z + Limb});
      b.bone(shin, {x, ankle, z}, {x - Limb - 1, 0, z - Limb},
             {x + Limb + 1, ankle, z + (3 * Limb)});
    }
  }
  const glm::vec3 neckAt{0, Leg + (Girth / 4), Body / 2};
  const glm::vec3 headAt = neckAt + glm::vec3{0, 58, 20};
  const auto neck = b.bone(front, neckAt, neckAt - glm::vec3{7, 4, 7}, headAt + glm::vec3{7, 0, 7});
  const auto head =
      b.bone(neck, headAt, headAt - glm::vec3{12, 8, 10}, headAt + glm::vec3{12, 16, 14});
  b.box(head, headAt + glm::vec3{-6, -6, 14}, headAt + glm::vec3{6, 4, 26});
  const glm::vec3 tailAt{0, Leg + (Girth / 4), -Body / 2};
  const glm::vec3 tailMid = tailAt + glm::vec3{0, 6, -30};
  const auto tail =
      b.bone(hind, tailAt, tailAt + glm::vec3{-4, -4, -30}, tailAt + glm::vec3{4, 8, 0});
  b.bone(tail, tailMid, tailMid + glm::vec3{-3, -3, -30}, tailMid + glm::vec3{3, 6, 0});
  addWalk(b.model, Leg, 4, 10);
  return b.model;
}

ModelData roundBodyOnFeet() {
  Builder b;
  b.model.skin = dwe::assets::ModelSkin{};
  b.model.primitives.emplace_back();
  const glm::vec3 none{0.0F};
  constexpr float Feet = 8.0F;
  constexpr float Ball = 44.0F;
  const auto root = b.bone(std::nullopt, {0, 0, 0}, none, none);
  const auto body =
      b.bone(root, {0, Feet, 0}, {-Ball / 2, Feet, -Ball / 2}, {Ball / 2, Feet + Ball, Ball / 2});
  b.bone(body, {0, Feet + (Ball / 3), Ball / 2}, {-8, Feet + 8, Ball / 2},
         {8, Feet + (Ball / 3), (Ball / 2) + 10});
  b.bone(body, {0, Feet + (Ball / 3), -Ball / 2}, {-4, Feet + 10, (-Ball / 2) - 20},
         {4, Feet + 18, -Ball / 2});
  for (const float side : {1.0F, -1.0F}) {
    const float x = side * Ball / 4;
    const auto thigh = b.bone(body, {x, Feet, 0}, {x - 4, Feet / 2, -4}, {x + 4, Feet + 2, 4});
    b.bone(thigh, {x, Feet / 2, 0}, {x - 5, 0, -6}, {x + 5, Feet / 2, 8});
  }
  return b.model;
}

ModelData longWingedBody() {
  Builder b;
  b.model.skin = dwe::assets::ModelSkin{};
  b.model.primitives.emplace_back();
  const glm::vec3 none{0.0F};
  constexpr float Hip = 110.0F;
  constexpr float Torso = 60.0F;
  constexpr float Head = 22.0F;
  constexpr float Half = 22.0F;
  constexpr float Limb = 4.0F;
  constexpr float Wing = 100.0F;
  constexpr float Waist = Hip + (Torso / 3.0F);
  constexpr float Top = Hip + Torso;
  constexpr float BodyAt = Hip + (0.2F * Torso);
  const auto root = b.bone(std::nullopt, {0, 0, 0}, none, none);
  const auto body = b.bone(root, {0, BodyAt, 0}, none, none);
  const auto pelvis = b.bone(body, {0, BodyAt, 0}, {-0.85F * Half, Hip, -Half / 2},
                             {0.85F * Half, Waist, Half / 2});
  const auto chest = b.bone(body, {0, BodyAt, 0}, {-Half, Waist, -Half / 2}, {Half, Top, Half / 2});
  b.bone(chest, {0, Top, 0}, {-Head / 2, Top, -Head / 2}, {Head / 2, Top + Head, Head * 0.8F});
  for (const float side : {1.0F, -1.0F}) {
    const float shoulderY = Top - 8.0F;
    const float in = side * Half;
    const float mid = side * (Half + Wing);
    const float tip = side * (Half + (2 * Wing));
    const auto inner = b.bone(chest, {in, shoulderY, 0}, {std::min(in, mid), shoulderY - Limb, -16},
                              {std::max(in, mid), shoulderY + Limb, 6});
    b.bone(inner, {mid, shoulderY, 0}, {std::min(mid, tip), shoulderY - Limb, -12},
           {std::max(mid, tip), shoulderY + Limb, 4});
  }
  for (const float side : {1.0F, -1.0F}) {
    const float x = side * Half / 2;
    const float low = x - Limb;
    const float high = x + Limb;
    const float knee = 0.53F * Hip;
    const float ankle = 0.12F * Hip;
    const auto thigh = b.bone(pelvis, {x, Hip, 0}, {std::min(low, high), knee, -Limb},
                              {std::max(low, high), Hip, Limb});
    const auto shin = b.bone(thigh, {x, knee, 0}, {std::min(low, high), ankle, -Limb},
                             {std::max(low, high), knee, Limb});
    b.bone(shin, {x, ankle, 0}, {std::min(low, high) - 2, 0, -6},
           {std::max(low, high) + 2, ankle, 18});
  }
  const glm::vec3 tailAt{0, Hip + 8, -Half / 2};
  const glm::vec3 tailMid = tailAt + glm::vec3{0, 2, -28};
  const auto tail =
      b.bone(pelvis, tailAt, tailAt + glm::vec3{-4, -4, -28}, tailAt + glm::vec3{4, 4, 0});
  b.bone(tail, tailMid, tailMid + glm::vec3{-3, -3, -28}, tailMid + glm::vec3{3, 3, 0});
  addWalk(b.model, BodyAt, 9, 12);
  return b.model;
}

} // namespace dwe::animation::fixtures
