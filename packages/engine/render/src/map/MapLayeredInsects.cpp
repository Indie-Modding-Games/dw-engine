#include <map/InsectPath.hpp>
#include <map/MapLayeredInsects.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

// What map_layers.slang draws of an insect.
enum InsectShape : std::uint8_t { InsectBody, ScaledWing, ClearWing, LeatherWing };

// How the insects of a kind look; lengths are parts of what they measure from wing tip to wing tip.
struct InsectLook {
  float size = 1.0F;
  InsectShape wing = ScaledWing;
  // Half the wing along the body, and half the body's length and width.
  float chord = 0.4F;
  glm::vec2 body{0.0F};
  // How dark the rim of the wing is, and how much is seen of it.
  float rim = 0.0F;
  float wingOpacity = 1.0F;
  glm::vec3 bodyColour{0.0F};
  std::array<glm::vec3, 4> colours{};
};

// By assets::MapInsectKind.
constexpr std::array InsectLooks{
    InsectLook{.size = 5.0F,
               .chord = 0.36F,
               .body = {0.2F, 0.07F},
               .rim = 0.12F,
               .wingOpacity = 0.85F,
               .bodyColour = {0.52F, 0.43F, 0.33F},
               .colours = {glm::vec3{0.8F, 0.72F, 0.58F}, glm::vec3{0.7F, 0.62F, 0.52F},
                           glm::vec3{0.86F, 0.82F, 0.74F}, glm::vec3{0.66F, 0.54F, 0.4F}}},
    InsectLook{.size = 1.3F,
               .chord = 0.0F,
               .body = {0.5F, 0.36F},
               .bodyColour = {0.1F, 0.1F, 0.11F},
               .colours = {glm::vec3{0.1F, 0.1F, 0.11F}, glm::vec3{0.15F, 0.13F, 0.11F},
                           glm::vec3{0.09F, 0.11F, 0.12F}, glm::vec3{0.13F, 0.13F, 0.12F}}},
    InsectLook{.size = 7.0F,
               .chord = 0.44F,
               .body = {0.24F, 0.05F},
               .rim = 0.38F,
               .bodyColour = {0.26F, 0.2F, 0.16F},
               .colours = {glm::vec3{0.86F, 0.52F, 0.2F}, glm::vec3{0.88F, 0.86F, 0.76F},
                           glm::vec3{0.42F, 0.58F, 0.8F}, glm::vec3{0.88F, 0.76F, 0.34F}}},
    InsectLook{.size = 10.0F,
               .wing = ClearWing,
               .chord = 0.24F,
               .body = {0.4F, 0.035F},
               .wingOpacity = 0.45F,
               .bodyColour = {0.12F, 0.42F, 0.5F},
               .colours = {glm::vec3{0.12F, 0.45F, 0.55F}, glm::vec3{0.72F, 0.24F, 0.14F},
                           glm::vec3{0.22F, 0.36F, 0.7F}, glm::vec3{0.3F, 0.5F, 0.22F}}},
    InsectLook{.size = 13.0F,
               .wing = LeatherWing,
               .chord = 0.24F,
               .body = {0.15F, 0.07F},
               .rim = 0.3F,
               .bodyColour = {0.16F, 0.13F, 0.15F},
               .colours = {glm::vec3{0.2F, 0.17F, 0.2F}, glm::vec3{0.18F, 0.15F, 0.16F},
                           glm::vec3{0.23F, 0.18F, 0.18F}, glm::vec3{0.17F, 0.15F, 0.2F}}},
};

const InsectLook& lookOf(const assets::MapInsects& insects) {
  return InsectLooks.at(static_cast<std::size_t>(insects.kind));
}

float depthOver(const assets::MapInsects& insects, const MapCamera& camera) {
  const auto floor = insects.foot ? camera.groundAt(*insects.foot, 0.0F) : std::nullopt;
  const float depth = floor ? camera.viewDepth(*floor) : insects.depth.value_or(MapFarClip);
  return std::clamp(depth, MapNearClip, MapFarClip);
}

// The light at the hours that have a whole picture, which only tell it by the hour.
glm::vec3 lightOf(const LayeredPush& push) {
  constexpr assets::PerHour<glm::vec3> Lights{glm::vec3{1.0F}, glm::vec3{0.95F, 0.82F, 0.78F},
                                              glm::vec3{0.4F, 0.48F, 0.64F}};
  glm::vec3 light{0.0F};
  for (std::size_t hour = 0; hour < Lights.size(); ++hour) {
    light += push.weight[hour] * (push.top[hour] > 0.0F ? Lights.front() : Lights[hour]);
  }
  return light;
}

// A moth shines by its lamp, whose light also goes through its wings, and is hardly seen far from
// it.
float lampOn(const assets::MapInsects& insects, const InsectPose& pose) {
  if (insects.kind != assets::MapInsectKind::Moth) {
    return 1.0F;
  }
  const float away = glm::length((pose.pixel - insects.at) / insects.reach);
  const float near = std::exp(-4.0F * away * away);
  return glm::mix(0.4F, 1.35F, near);
}

// Turns what an insect measures into background pixels: along the body, across it and up.
struct InsectFrame {
  glm::vec2 along;
  glm::vec2 across;
  glm::vec2 up;
};

InsectFrame frameOf(const InsectPose& pose) {
  constexpr float Slanted = 0.75F;
  constexpr float Upright = 0.66F;
  return {.along = {pose.ahead.x, pose.ahead.y * Slanted},
          .across = {-pose.ahead.y, pose.ahead.x * Slanted},
          .up = {0.0F, -Upright}};
}

// One insect, with what all the corners of its parts share.
class InsectDrawer {
public:
  InsectDrawer(MapLayeredQuads& quads, const MapCamera& camera, const LayeredVertex& look,
               float depth)
      : quads_{quads}, camera_{camera}, look_{look}, depth_{depth} {}

  // A part over the lines `right` and `down` from its middle, or from the hinge of a wing.
  void part(InsectShape shape, glm::vec2 from, glm::vec2 right, glm::vec2 down, glm::vec4 colour,
            float light) {
    const float first = shape == InsectBody ? -1.0F : 0.0F;
    const auto corner = [&](float x, float y) {
      LayeredVertex vertex = look_;
      vertex.position = camera_.backgroundToClip(from + (right * x) + (down * y), depth_);
      vertex.uv = {x, y};
      vertex.part = {glm::vec3{colour} * light, colour.a};
      vertex.row.x = static_cast<float>(shape);
      return vertex;
    };
    quads_.add(
        {corner(first, -1.0F), corner(1.0F, -1.0F), corner(first, 1.0F), corner(1.0F, 1.0F)});
  }

private:
  MapLayeredQuads& quads_;
  const MapCamera& camera_;
  const LayeredVertex& look_;
  float depth_;
};

void addWings(InsectDrawer& drawer, const InsectLook& look, const InsectPose& pose, float size,
              glm::vec3 colour) {
  const InsectFrame frame = frameOf(pose);
  const float flat = std::cos(pose.raise);
  const float high = std::sin(pose.raise);
  // One can see through those of a dragonfly.
  constexpr glm::vec3 Clear{0.86F, 0.93F, 0.95F};
  const glm::vec3 seen = look.wing == ClearWing ? glm::mix(colour, Clear, 0.8F) : colour;
  // The one of the far side first; the light comes from the left, and takes the wing it sees flat.
  const float farther = frame.across.y < 0.0F ? 1.0F : -1.0F;
  for (const float side : {farther, -farther}) {
    const glm::vec2 out = (frame.across * (side * flat)) + (frame.up * high);
    const float light = 0.86F + (0.14F * flat) - (0.12F * high * glm::sign(out.x));
    drawer.part(look.wing, pose.pixel, out * (0.5F * size), frame.along * (-look.chord * size),
                {seen, look.rim}, light);
  }
}

} // namespace

void MapLayeredInsects::load(std::span<const assets::MapInsects> insects, const MapCamera& camera) {
  seconds_ = 0.0;
  for (const assets::MapInsects& group : insects) {
    swarms_.push_back({.insects = group, .depth = depthOver(group, camera)});
  }
  std::ranges::stable_sort(swarms_, std::greater{}, &Swarm::depth);
}

void MapLayeredInsects::start(const LayeredPush& push, float shade, bool living) {
  next_ = living ? 0 : swarms_.size();
  hours_ = push.weight;
  light_ = lightOf(push) * shade;
}

void MapLayeredInsects::addBehind(MapLayeredQuads& quads, const MapCamera& camera, float depth) {
  while (next_ < swarms_.size() && swarms_[next_].depth > depth) {
    add(quads, camera, swarms_[next_]);
    ++next_;
  }
}

void MapLayeredInsects::add(MapLayeredQuads& quads, const MapCamera& camera,
                            const Swarm& swarm) const {
  const assets::MapInsects& insects = swarm.insects;
  float shown = 0.0F;
  for (std::size_t hour = 0; hour < hours_.size(); ++hour) {
    shown += insects.hours[hour] ? hours_[hour] : 0.0F;
  }
  const InsectLook& look = lookOf(insects);
  const float size = insects.size.value_or(look.size);
  const glm::vec2 far = insects.reach + size;
  const glm::vec2 seen = camera.scroll();
  if (shown <= 0.0F || glm::any(glm::lessThan(insects.at + far, seen)) ||
      glm::any(glm::greaterThan(insects.at - far, seen + camera.visibleSize()))) {
    return;
  }
  for (std::int32_t index = 0; index < insects.count; ++index) {
    const InsectPose pose = insectAt(insects, index, seconds_);
    const auto turn = static_cast<std::size_t>(index);
    const glm::vec3 colour = insects.colours.empty()
                                 ? look.colours.at(turn % look.colours.size())
                                 : insects.colours[turn % insects.colours.size()];
    const glm::vec3 light = light_ * lampOn(insects, pose);
    const LayeredVertex wings{.place = pose.pixel / camera.desc().backgroundSize,
                              .pictures = {0, 0, 0, LayerInsect},
                              .tint = {1.0F, shown * look.wingOpacity}};
    if (look.chord > 0.0F) {
      InsectDrawer drawer{quads, camera, wings, swarm.depth};
      addWings(drawer, look, pose, size, colour * light);
    }
    LayeredVertex body = wings;
    body.tint.y = shown;
    const InsectFrame frame = frameOf(pose);
    const bool coloured = look.wing != ScaledWing || look.chord <= 0.0F;
    InsectDrawer{quads, camera, body, swarm.depth}.part(
        InsectBody, pose.pixel, frame.along * (look.body.x * size),
        frame.across * (look.body.y * size), {(coloured ? colour : look.bodyColour) * light, 0.0F},
        1.0F);
  }
}

} // namespace dwe::render
