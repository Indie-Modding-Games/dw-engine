#include "story/props/StoryLedgeFall.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <Field.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <MapCamera.hpp>
#include <MapLayerPart.hpp>
#include <RenderMapLayers.hpp>
#include <ScriptMotion.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "story/props/StoryCharacters.hpp"

namespace dwe::app {

namespace {

constexpr std::uint64_t StoneSeed = 0x4C45;

// gcan08_1's objects: the ledge whole in two pictures, the same cracked, and the front of the map
// with a hole where the canyon shows.
constexpr std::array<std::size_t, 2> WholeLedge{0, 1};
constexpr std::size_t CrackedLedge = 2;
constexpr std::size_t MapFront = 7;

// The outlines of the parts in the picture of the cracked ledge, and where that picture is on the
// map.
constexpr glm::vec2 CrackedCorner{64.0F, 64.0F};
constexpr std::array<glm::vec2, 14> HighPart{{{20, 45},
                                              {24, 30},
                                              {35, 16},
                                              {57, 12},
                                              {97, 10},
                                              {99, 12},
                                              {96, 30},
                                              {95, 39},
                                              {76, 57},
                                              {70, 54},
                                              {48, 54},
                                              {40, 56},
                                              {27, 66},
                                              {23, 56}}};
constexpr std::array<glm::vec2, 8> LowPart{
    {{13, 74}, {47, 54}, {76, 54}, {76, 58}, {71, 73}, {47, 91}, {37, 97}, {14, 97}}};
constexpr std::array<glm::vec2, 5> FootPart{{{14, 97}, {37, 97}, {35, 118}, {24, 118}, {16, 112}}};
constexpr std::array<std::span<const glm::vec2>, LedgeParts> Outlines{HighPart, LowPart, FootPart};

constexpr std::array<glm::vec2, 4> CrackPixels{{{163, 78}, {158, 104}, {140, 122}, {112, 154}}};
constexpr std::array<glm::vec2, 4> RimPixels{{{86, 106}, {92, 86}, {78, 140}, {82, 176}}};

// Where the picture of the map's front ends: a part that gets there is behind it, and gone.
constexpr float FrontBottom = 303.0F;
constexpr glm::vec2 OutOfSight{0.0F, 4000.0F};
// The rows of a turned part overlap by this, so that nothing shows between them.
constexpr float RowOverlap = 0.25F;

constexpr std::string_view StoneModel = "model/etcna/iwa";
constexpr float StoneModelSide = 780.0F;
// The model is a dark rock and the clouds are of another ground: these make them the canyon's.
constexpr glm::vec4 StoneTint{2.0F, 2.2F, 2.5F, 1.0F};
constexpr glm::vec3 DustTint{0.5F, 0.62F, 0.66F};

struct Extent {
  glm::vec2 low{0.0F};
  glm::vec2 high{0.0F};
};

Extent extentOf(std::span<const glm::vec2> outline) {
  Extent extent{outline.front(), outline.front()};
  for (const glm::vec2 point : outline) {
    extent.low = glm::min(extent.low, point);
    extent.high = glm::max(extent.high, point);
  }
  return extent;
}

glm::vec2 middleOf(std::span<const glm::vec2> outline) {
  const Extent extent = extentOf(outline);
  return (extent.low + extent.high) * 0.5F;
}

// The rows of pixels inside an outline.
std::vector<render::PixelRect> rowsOf(std::span<const glm::vec2> outline) {
  std::vector<render::PixelRect> rows;
  const Extent extent = extentOf(outline);
  for (float y = extent.low.y; y < extent.high.y; y += 1.0F) {
    std::vector<float> crossed;
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const glm::vec2 from = outline[i];
      const glm::vec2 to = outline[(i + 1) % outline.size()];
      const float middle = y + 0.5F;
      if ((from.y <= middle) != (to.y <= middle)) {
        crossed.push_back(from.x + ((to.x - from.x) * (middle - from.y) / (to.y - from.y)));
      }
    }
    std::ranges::sort(crossed);
    for (std::size_t i = 0; i + 1 < crossed.size(); i += 2) {
      const float first = std::round(crossed[i]);
      const float last = std::round(crossed[i + 1]);
      if (last > first) {
        rows.push_back({.origin = {first, y}, .size = {last - first, 1.0F + RowOverlap}});
      }
    }
  }
  return rows;
}

glm::vec3 floorAt(const render::MapCamera& camera, glm::vec2 pixel) {
  return camera.groundAt(pixel, 0.0F).value_or(glm::vec3{0.0F});
}

LedgePlace ledgeOn(const render::MapCamera& camera) {
  LedgePlace place;
  for (std::size_t part = 0; part < LedgeParts; ++part) {
    place.parts.at(part) = floorAt(camera, CrackedCorner + middleOf(Outlines.at(part)));
  }
  for (std::size_t i = 0; i < CrackPixels.size(); ++i) {
    place.crack.at(i) = floorAt(camera, CrackPixels.at(i));
    place.rim.at(i) = floorAt(camera, RimPixels.at(i));
  }
  return place;
}

std::vector<render::MapLayerPart> ledgeParts() {
  std::vector<render::MapLayerPart> parts;
  for (const std::span<const glm::vec2> outline : Outlines) {
    parts.push_back({.rows = rowsOf(outline), .middle = CrackedCorner + middleOf(outline)});
  }
  return parts;
}

std::vector<glm::vec3> feetOf(const game::field::Field& field,
                              std::initializer_list<std::int64_t> fallers) {
  std::vector<glm::vec3> feet;
  for (const std::int64_t faller : fallers) {
    if (const auto entity = storyCharacter(field, faller)) {
      glm::vec3 place = field.actors().timing().drawnPose(*entity, 1.0F).position;
      place.y = 0.0F;
      feet.push_back(place);
    }
  }
  return feet;
}

} // namespace

StoryLedgeFall::StoryLedgeFall(FieldFeature& scene) : scene_{&scene}, fall_{StoneSeed} {}

void StoryLedgeFall::take(const session::LedgeMoves& moves) {
  const render::MapCamera* camera = scene_->parts().view.camera.camera();
  if (camera == nullptr) {
    return;
  }
  core::logDebug("[mod:story] the ledge: moment {}", static_cast<int>(moves.moment));
  switch (moves.moment) {
  case session::LedgeMoment::Tremble:
    fall_.tremble(ledgeOn(*camera));
    break;
  case session::LedgeMoment::Break:
    fall_.fall();
    break;
  case session::LedgeMoment::Land:
    fall_.land(moves.seconds, feetOf(scene_->field(),
                                     {game::story::PlayerScriptId, game::story::PartnerScriptId}));
    break;
  case session::LedgeMoment::LandAlone:
    fall_.land(moves.seconds, feetOf(scene_->field(), {game::story::PlayerScriptId}));
    break;
  }
}

void StoryLedgeFall::show() {
  showShadows();
  if (fall_.active() || stonesShown_) {
    showStones();
  }
  if (!fall_.active()) {
    return;
  }
  if (fall_.broken()) {
    showParts();
  }
  FieldEffects& effects = scene_->parts().overlays.fx.fieldEffects();
  for (const LedgeDust& dust : fall_.rubble().takeDust()) {
    effects.addDust(OriginalPoint{core::fromOriginalAxes(dust.place)}, dust.size, DustTint);
  }
}

void StoryLedgeFall::showShadows() {
  const std::optional<float> floor = fall_.landingFloor();
  if (floor || shadowsBelow_) {
    FieldStage stage = scene_->parts().queries.stage();
    stage.shadowFloor = floor;
    scene_->setStage(stage);
  }
  shadowsBelow_ = floor.has_value();
}

void StoryLedgeFall::showParts() {
  const render::MapCamera* camera = scene_->parts().view.camera.camera();
  render::MapDepthLayers& layers = scene_->parts().view.camera.mapLayers();
  if (camera == nullptr) {
    return;
  }
  if (layers.part(CrackedLedge, 1) == nullptr) {
    layers.breakUp(CrackedLedge, ledgeParts());
    for (const std::size_t whole : WholeLedge) {
      layers.setHidden(whole, true);
    }
    layers.setLying(MapFront, true);
    layers.setHidden(MapFront, false);
  }
  bool seen = false;
  for (std::size_t part = 0; part < LedgeParts; ++part) {
    const LedgePartMove move = fall_.part(part);
    const glm::vec2 middle = CrackedCorner + middleOf(Outlines.at(part));
    const glm::vec3 below = floorAt(*camera, middle) - glm::vec3{0.0F, move.down, 0.0F};
    const auto now = camera->projectToBackground(below);
    const glm::vec2 fallen = now ? now->pixel - middle : OutOfSight;
    const float lowest = CrackedCorner.y + extentOf(Outlines.at(part)).high.y + fallen.y;
    const bool gone = lowest > FrontBottom;
    layers.movePart(CrackedLedge, static_cast<std::int32_t>(part) + 1,
                    gone ? OutOfSight : fallen + glm::vec2{move.across, 0.0F}, move.turn);
    seen = seen || !gone;
  }
  layers.setHidden(CrackedLedge, !seen);
}

void StoryLedgeFall::showStones() {
  const auto id = assets::AssetId::parse(StoneModel);
  if (!id) {
    return;
  }
  std::vector<PropPlace> places;
  for (const LedgeStone& stone : fall_.rubble().stones()) {
    const glm::mat4 turned =
        glm::rotate(glm::translate(glm::mat4{1.0F}, stone.place), stone.turn, stone.axis);
    places.push_back({.world = glm::scale(turned, glm::vec3{stone.size / StoneModelSide}),
                      .joints = {},
                      .tint = StoneTint});
  }
  stonesShown_ = !places.empty();
  scene_->parts().maps.props.setPosedProps(*id, std::move(places));
}

} // namespace dwe::app
