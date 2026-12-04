#include "CurlingStones.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/core/math.hpp>
#include <dwe/core/original_math.hpp>
#include <dwe/render/map_camera.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cstddef>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

// KAR_start reads the stones' model (\ETCDAT\KARRING.TMD); KAR_renderScene draws one object of it
// a stone (stoneModelObject).
constexpr std::string_view StoneModel = "model/etcdat/karring";
// KAR_renderScene: a waiting stone is drawn with the racks' own view, the eye 3320 in front of the
// racks (KAR_D_8005B580) at GsSetProjection(0x200), over everything the map draws (its own ordering
// table sorted in front). Here the stone goes on the ray through that point of the screen, part of
// the way from the camera to the ground, at the size that view gives it.
constexpr float RackDistance = 3320.0F;
constexpr float RackProjection = 512.0F;
constexpr float RackDepth = 0.5F;
constexpr float RackTilt =
    0x96 * 2.0F * std::numbers::pi_v<float> / static_cast<float>(core::OriginalAnglePerTurn);
constexpr float HeldDrop = 0x78;
// KAR_renderAimArrow's POLY_FT4s: the image at VRAM (640, 0) with the CLUT at (0x80, 0x1E6), the
// rink's first 4-bit image and its ninth palette (overworld.c: loadMapImage2 puts palette i at
// x = 16 i); a dot of 16 x 16 at texels (0x18, 0x28), the head at (0x28, 0x28), 16 pixels square
// on the screen about the point.
constexpr std::string_view ArrowImage = "map/frzl17/texture4/000";
constexpr glm::vec2 ArrowImageSize{256.0F, 88.0F};
constexpr std::size_t ArrowPalette = 8;
constexpr glm::vec2 DotTexel{0x18, 0x28};
constexpr glm::vec2 HeadTexel{0x28, 0x28};
constexpr float ArrowHalf = 8.0F;
constexpr float ArrowSide = 16.0F;
// The head's quad is 15 texels unless it points straight (setUVWH 16 at 0x800).
constexpr std::int32_t StraightHead = 0x800;
// A primitive's colour over 0x80 draws the texture as is.
constexpr float ColorOne = 128.0F;

// A stone of the model: its object shown, the others hidden (one joint each).
PropPlace stonePlace(glm::mat4 world, std::size_t object) {
  std::vector<glm::mat4> joints(game::curling::StoneModelObjects, glm::mat4{0.0F});
  joints.at(object) = glm::mat4{1.0F};
  return {.world = world, .joints = std::move(joints), .tint = glm::vec4{1.0F}};
}

glm::mat4 turned(glm::vec3 at, std::int32_t rotation) {
  return glm::rotate(glm::translate(glm::mat4{1.0F}, at), assets::yawFromOriginal(rotation),
                     glm::vec3{0.0F, 1.0F, 0.0F});
}

// The map camera's pixels a unit across the screen at a ground point.
std::optional<float> mapPixelsAt(const render::MapCamera& camera, glm::vec3 under,
                                 const glm::mat4& eyeSpace) {
  const glm::vec3 across = glm::normalize(glm::vec3{eyeSpace[0]});
  const std::optional<glm::vec2> from = camera.worldToWindow(under);
  const std::optional<glm::vec2> to = camera.worldToWindow(under + (across * 100.0F));
  if (!from || !to) {
    return std::nullopt;
  }
  const float pixels = glm::length(*to - *from) / camera.scale() / 100.0F;
  if (pixels <= 0.0F) {
    return std::nullopt;
  }
  return pixels;
}

// Where a waiting stone is drawn: its point of the racks' view on the screen (x across, its height
// down, about the screen's centre), as the map's camera shows a stone there.
std::optional<glm::mat4> rackPlace(const render::MapCamera& camera,
                                   const game::curling::Stone& stone, float ground) {
  const float pixels = RackProjection / RackDistance;
  const glm::vec2 offset{static_cast<float>(stone.position.x) * pixels,
                         static_cast<float>(stone.height) * pixels};
  const glm::vec2 window = (camera.viewportSize() * 0.5F) + (offset * camera.scale());
  const std::optional<glm::vec3> under = camera.pickGround(window, ground);
  if (!under) {
    return std::nullopt;
  }
  const glm::mat4 eyeSpace = glm::inverse(camera.view());
  const std::optional<float> mapPixels = mapPixelsAt(camera, *under, eyeSpace);
  if (!mapPixels) {
    return std::nullopt;
  }
  const glm::vec3 eye{eyeSpace[3]};
  const glm::vec3 at = eye + ((*under - eye) * RackDepth);
  // The racks' view looks straight at them: the stone faces the map camera as it faces that view,
  // tipped 0x96 about the screen's x and turned by its spin (KAR_setupMatch, KAR_renderScene).
  glm::mat4 place = glm::translate(glm::mat4{1.0F}, at) * glm::mat4{glm::mat3{eyeSpace}};
  place = glm::rotate(place, RackTilt, glm::vec3{1.0F, 0.0F, 0.0F});
  place = glm::rotate(place, assets::yawFromOriginal(stone.spin), glm::vec3{0.0F, 1.0F, 0.0F});
  return glm::scale(place, glm::vec3{pixels / *mapPixels * RackDepth});
}

glm::vec3 heldPoint(const FieldFeature& scene, const game::curling::Match& match, std::size_t team,
                    const game::curling::Stone& stone, float ground) {
  const game::field::Field& field = scene.field();
  std::optional<glm::vec3> hand;
  if (team == game::curling::PlayerTeam) {
    hand = scene.parts().actors.actorPoses.entityNodePoint(field.playerEntity(),
                                                           CurlingPlayerHandNode);
  } else if (match.opponent() == game::curling::Opponent::MetalMamemon) {
    if (const auto rival = field.npcs().entityOf(CurlingOpponentScriptId)) {
      hand = scene.parts().actors.actorPoses.entityNodePoint(*rival, CurlingSecondOpponentHandNode);
    }
  }
  if (!hand) {
    return curlingWorldPoint(stone.position.x, stone.position.z, ground);
  }
  return glm::vec3{hand->x, hand->y - HeldDrop, hand->z};
}

std::optional<glm::mat4> stoneWorld(const FieldFeature& scene, const game::curling::Match& match,
                                    std::size_t team, const game::curling::Stone& stone,
                                    float ground) {
  if (stone.state < 0) {
    return rackPlace(scene.parts().view.camera.mapCamera(), stone, ground);
  }
  if (stone.state == 0) {
    return turned(heldPoint(scene, match, team, stone, ground), 0);
  }
  return turned(curlingWorldPoint(stone.position.x, stone.position.z, ground), stone.spin);
}

std::vector<PropPlace> stonePlaces(const FieldFeature& scene, const game::curling::Match& match,
                                   float ground) {
  std::vector<PropPlace> stones;
  const auto& teams = match.teams();
  for (std::size_t team = 0; team < teams.size(); ++team) {
    for (std::size_t index = 0; index < teams[team].stones.size(); ++index) {
      if (!match.stoneDrawn(team, index)) {
        continue;
      }
      const game::curling::Stone& stone = teams[team].stones.at(index);
      if (const auto world = stoneWorld(scene, match, team, stone, ground)) {
        stones.push_back(stonePlace(*world, game::curling::stoneModelObject(team, stone)));
      }
    }
  }
  return stones;
}

// setUVWH(0x18, 0x38, 16, -16) on (x-8, y+8), (x+8, y+8), (x-8, y-8), (x+8, y-8).
void dotCorners(PointQuad& quad) {
  quad.offsets = {glm::vec2{-ArrowHalf, ArrowHalf}, glm::vec2{ArrowHalf, ArrowHalf},
                  glm::vec2{-ArrowHalf, -ArrowHalf}, glm::vec2{ArrowHalf, -ArrowHalf}};
  quad.texels = {DotTexel + glm::vec2{0.0F, ArrowSide}, DotTexel + glm::vec2{ArrowSide, ArrowSide},
                 DotTexel, DotTexel + glm::vec2{ArrowSide, 0.0F}};
}

// The corners (-8, 8), (8, 8), (-8, -8), (8, -8) turned by KAR_rotatePoint.
void headCorners(PointQuad& quad, std::int32_t turn) {
  const std::int32_t cosine = core::original::rcos(turn);
  const std::int32_t sine = core::original::rsin(turn);
  const auto rotated = [&](std::int32_t x, std::int32_t z) {
    return glm::vec2{static_cast<float>(((x * cosine) / 4096) - ((z * sine) / 4096)),
                     static_cast<float>(((x * sine) / 4096) + ((z * cosine) / 4096))};
  };
  const auto half = static_cast<std::int32_t>(ArrowHalf);
  quad.offsets = {rotated(-half, half), rotated(half, half), rotated(-half, -half),
                  rotated(half, -half)};
  const float side = turn == StraightHead ? ArrowSide : ArrowSide - 1.0F;
  quad.texels = {HeadTexel, HeadTexel + glm::vec2{side, 0.0F}, HeadTexel + glm::vec2{0.0F, side},
                 HeadTexel + glm::vec2{side, side}};
}

PointQuad arrowQuad(const game::curling::AimArrow& arrow, std::size_t dot, float ground) {
  const game::curling::Point at = arrow.dots.at(dot);
  PointQuad quad{.point = curlingWorldPoint(at.x, at.z, ground),
                 .image = std::string{ArrowImage},
                 .palette = ArrowPalette,
                 .imageSize = ArrowImageSize};
  const float grey = static_cast<float>(arrow.shades.at(dot)) / ColorOne;
  quad.color = glm::vec4{grey, grey, grey, 1.0F};
  if (dot + 1 < game::curling::AimDots) {
    dotCorners(quad);
  } else {
    headCorners(quad, arrow.headTurn);
  }
  return quad;
}

// KAR_renderAimArrow: a dot a point, the last one the head turned along the line, each grey over
// the texture; one dot left out.
std::vector<PointQuad> aimArrowQuads(const game::curling::Match& match, float ground) {
  std::vector<PointQuad> quads;
  if (!match.aimArrow()) {
    return quads;
  }
  const game::curling::AimArrow& arrow = *match.aimArrow();
  for (std::size_t dot = 0; dot < game::curling::AimDots; ++dot) {
    if (dot != arrow.hidden) {
      quads.push_back(arrowQuad(arrow, dot, ground));
    }
  }
  return quads;
}

} // namespace

glm::vec3 curlingWorldPoint(std::int32_t x, std::int32_t z, float ground) {
  glm::vec3 world =
      core::fromOriginalAxes(glm::vec3{static_cast<float>(x), 0.0F, static_cast<float>(z)});
  world.y = ground;
  return world;
}

void showCurlingStones(FieldFeature& scene, const game::curling::Match* match) {
  const auto model = assets::AssetId::parse(StoneModel);
  if (!model) {
    return;
  }
  if (match == nullptr) {
    scene.parts().maps.props.setPosedProps(*model, {});
    scene.parts().overlays.storyOverlay.setPointQuads({});
    return;
  }
  const float ground = scene.field().player().position.y;
  scene.parts().maps.props.setPosedProps(*model, stonePlaces(scene, *match, ground));
  scene.parts().overlays.storyOverlay.setPointQuads(aimArrowQuads(*match, ground));
}

void clearCurlingStones(FieldFeature& scene) {
  if (const auto model = assets::AssetId::parse(StoneModel)) {
    scene.parts().maps.props.setPosedProps(*model, {});
  }
  scene.parts().overlays.storyOverlay.setPointQuads({});
}

} // namespace dwe::app
