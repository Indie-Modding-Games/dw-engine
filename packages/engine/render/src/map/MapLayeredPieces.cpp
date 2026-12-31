#include <map/MapLayeredJets.hpp>
#include <map/MapLayeredMotion.hpp>
#include <map/MapLayeredPieces.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>

namespace dwe::render {

namespace {

float depthOf(const assets::MapPiece& piece, glm::vec2 carried, const MapCamera& camera) {
  float depth = piece.depth.value_or(MapFarClip);
  if (piece.foot) {
    if (const auto floor = camera.groundAt(*piece.foot + carried, 0.0F)) {
      depth = camera.viewDepth(*floor);
    }
  }
  return std::clamp(depth, MapNearClip, MapFarClip);
}

std::uint32_t lightFlags(const assets::MapPiece& piece,
                         std::span<const assets::MapLampLight> lights) {
  if (piece.glow) {
    return LayerGlow;
  }
  return foreignToLamps(piece, lights) ? LayerLit | LayerForeign : LayerLit;
}

float reachWithJets(const assets::MapPiece& piece) {
  float reach = reachOf(piece) + piece.shy;
  for (const assets::MapJet& jet : piece.jets) {
    reach = std::max(reach, reachOf(jet, piece.position, piece.position + piece.size));
  }
  return reach;
}

// The colour of a jet's water at the hours that are shown. A small light picture of an hour lights
// it in the shader; where the hour has a whole picture it can only be known from the hour.
glm::vec3 jetColour(const LayeredPush& push) {
  constexpr assets::PerHour<glm::vec3> Hours{glm::vec3{0.84F, 0.91F, 0.93F},
                                             glm::vec3{0.78F, 0.72F, 0.74F},
                                             glm::vec3{0.35F, 0.47F, 0.59F}};
  glm::vec3 colour{0.0F};
  for (std::size_t hour = 0; hour < Hours.size(); ++hour) {
    colour += push.weight[hour] * (push.top[hour] > 0.0F ? Hours.front() : Hours[hour]);
  }
  return colour;
}

// How fine a piece is cut to bend and, where it opens, for the opening to look round.
glm::uvec2 cellsOf(const assets::MapPiece& piece, bool living, bool opened) {
  constexpr float OpenCell = 12.0F;
  constexpr float MostCells = 32.0F;
  const std::uint32_t strips = living ? stripsOf(piece) : 1;
  const glm::uvec2 cells = bendsAlongHeight(piece) ? glm::uvec2{1, strips} : glm::uvec2{strips, 1};
  return opened
             ? glm::max(cells,
                        glm::uvec2{glm::clamp(glm::ceil(piece.size / OpenCell), 1.0F, MostCells)})
             : cells;
}

bool holds(glm::vec2 from, glm::vec2 to, glm::vec2 point) {
  return point.x >= from.x && point.y >= from.y && point.x < to.x && point.y < to.y;
}

} // namespace

void MapLayeredPieces::load(const assets::MapLayerImages& images,
                            const MapLayeredTextures& textures, const MapCamera& camera) {
  const assets::MapLayers& layers = images.layers;
  const auto scale = static_cast<float>(images.scale);
  mapSize_ = camera.desc().backgroundSize;
  fresh_ = true;
  for (const assets::MapPiece& piece : layers.pieces) {
    const glm::vec2 sheet =
        textures.find(piece.picture[assets::DayHour]).size / piece.scale.value_or(scale);
    pieces_.push_back({.piece = piece,
                       .depth = depthOf(piece, glm::vec2{0.0F}, camera),
                       .reach = reachWithJets(piece),
                       .pictures = {textures.find(piece.picture), lightFlags(piece, layers.lights)},
                       .uvScale = 1.0F / sheet,
                       .uvFrom = piece.from.value_or(piece.position) / sheet});
  }
  std::ranges::stable_sort(pieces_, std::greater{}, &Piece::depth);
  loadOpenings(images);
  insects_.load(layers.insects, camera);
}

void MapLayeredPieces::loadOpenings(const assets::MapLayerImages& images) {
  std::size_t openings = 0;
  for (Piece& piece : pieces_) {
    const assets::MapPiece& rest = piece.piece;
    const assets::Image* sheet = images.find(rest.picture[assets::DayHour]);
    if (sheet != nullptr && mayOpen(rest)) {
      openings_.add({{.origin = rest.position, .size = rest.size},
                     *sheet,
                     {.origin = piece.uvFrom, .size = rest.size * piece.uvScale}},
                    piece.depth);
      piece.opening = openings++;
    }
  }
}

void MapLayeredPieces::follow(const MapLayerInstances& objects, const MapSwitches& switches) {
  for (Piece& piece : pieces_) {
    const std::optional<std::size_t>& object = piece.piece.tie.object;
    piece.shown = objects.shown(piece.piece.tie, switches);
    const glm::vec2 carried = object ? objects.moved(*object) : glm::vec2{0.0F};
    moved_ = moved_ || carried != piece.carried;
    piece.carried = carried;
    // One that names no part goes with the first.
    const MapLayerPart* part =
        object ? objects.part(*object, std::max(piece.piece.part, 1)) : nullptr;
    piece.lying = object && objects.lying(*object);
    piece.gone =
        part != nullptr ? MapLayerPart{.offset = part->offset, .turn = part->turn} : MapLayerPart{};
  }
}

void MapLayeredPieces::sort(const MapCamera& camera) {
  if (!std::exchange(moved_, false)) {
    return;
  }
  for (Piece& piece : pieces_) {
    piece.depth = depthOf(piece.piece, piece.carried, camera);
  }
  std::ranges::stable_sort(pieces_, std::greater{}, &Piece::depth);
}

void MapLayeredPieces::update(double seconds, glm::vec2 player, const MapSwitches& switches) {
  insects_.update(seconds);
  const bool fresh = std::exchange(fresh_, false);
  for (Piece& piece : pieces_) {
    const bool on = !piece.piece.trigger || !switches || switches(*piece.piece.trigger);
    if (fresh) {
      piece.state.pace = on ? 1.0F : 0.0F;
    }
    piece.state.update(piece.piece, seconds, player, on);
  }
}

void MapLayeredPieces::addFrame(const Piece& piece, const MapCamera& camera, bool living,
                                std::int32_t frame, glm::vec2 tint) {
  const glm::vec2 first = piece.piece.position + piece.carried;
  const glm::vec2 size = piece.piece.size;
  const glm::ivec2 cell{frame % piece.piece.columns, frame / piece.piece.columns};
  const glm::vec2 uvFirst = piece.uvFrom + (size * glm::vec2{cell} * piece.uvScale);
  const glm::vec2 gone = living ? piece.state.moved(piece.piece) : glm::vec2{0.0F};
  const bool opened = piece.opening && openings_.opened(*piece.opening);
  // What has its own light shines through it.
  const bool hazed = haze_ && !piece.piece.glow;
  const auto vertex = [&](glm::vec2 at) {
    const glm::vec2 rest = first + (at * size);
    const glm::vec2 now = living
                              ? movedPixel(piece.piece, rest - piece.carried, piece.state.seconds) +
                                    piece.carried + gone
                              : rest;
    const glm::vec2 seen = movedWith(piece.gone, now, first + (size * 0.5F));
    const float left = opened ? openings_.leftAt(*piece.opening, seen) : 1.0F;
    const float depth = piece.lying ? floorDepth(camera, seen, piece.depth) : piece.depth;
    return LayeredVertex{.position = camera.backgroundToClip(seen, depth),
                         .uv = uvFirst + (at * size * piece.uvScale),
                         .place = rest / mapSize_,
                         .pictures = piece.pictures,
                         .part = {uvFirst, uvFirst + (size * piece.uvScale)},
                         .tint = {tint.x, tint.y * left},
                         .banks = hazed ? haze_->banks(seen) : glm::vec4{0.0F},
                         .haze = hazed ? haze_->colour : glm::vec4{0.0F},
                         .far = hazed ? haze_->far(seen.y) : 0.0F};
  };
  const glm::uvec2 cells = cellsOf(piece.piece, living, opened);
  for (std::uint32_t row = 0; row < cells.y; ++row) {
    for (std::uint32_t column = 0; column < cells.x; ++column) {
      const glm::vec2 low = glm::vec2{column, row} / glm::vec2{cells};
      const glm::vec2 high = glm::vec2{column + 1, row + 1} / glm::vec2{cells};
      quads_.add({vertex(low), vertex({high.x, low.y}), vertex({low.x, high.y}), vertex(high)});
    }
  }
}

void MapLayeredPieces::nameFacings(MapFacings& facings) const {
  for (const Piece& piece : pieces_) {
    if (!piece.piece.faces.empty()) {
      facings.show(piece.piece.faces, piece.piece.speed);
    }
  }
}

void MapLayeredPieces::add(const Piece& piece, const MapCamera& camera, const TurnFrame& turn,
                           float shade, float present, bool living) {
  const float seen = present * (living ? 1.0F - piece.state.gone : 1.0F);
  addFrame(piece, camera, living, turn.frame, {shade, seen});
  if (turn.nextOpacity > 0.0F) {
    addFrame(piece, camera, living, turn.next, {shade, turn.nextOpacity * seen});
  }
}

void MapLayeredPieces::addJets(const Piece& piece, const MapCamera& camera, const glm::vec3& colour,
                               float shade) {
  water_.clear();
  for (const assets::MapJet& jet : piece.piece.jets) {
    addJet(water_, jet, piece.state.seconds);
  }
  for (LayeredPoint& water : water_) {
    water.pixel += piece.carried;
    addPoint(quads_, camera, water, piece.depth,
             {.place = water.pixel / mapSize_,
              .pictures = {0, 0, 0, LayerLit},
              .part = {colour, 1.0F},
              .tint = {shade, piece.state.pace}});
  }
}

void MapLayeredPieces::draw(DrawContext& context, const MapCamera& camera,
                            const MapLayeredPipelines& pipelines, const LayeredPush& push,
                            MapFacings& facings, float shade, bool living,
                            const std::optional<HazeShown>& haze) {
  haze_ = haze;
  quads_.clear();
  sort(camera);
  insects_.start(push, shade, living);
  const glm::vec2 seenFrom = camera.scroll();
  const glm::vec2 seenTo = seenFrom + camera.visibleSize();
  for (const Piece& piece : pieces_) {
    insects_.addBehind(quads_, camera, piece.depth);
    const glm::vec2 corner = piece.piece.position + piece.carried;
    const float reach =
        piece.reach + (piece.gone.turn == 0.0F ? 0.0F : glm::length(piece.piece.size));
    const glm::vec2 first = corner + piece.gone.offset - reach;
    const glm::vec2 last = corner + piece.gone.offset + piece.piece.size + reach;
    const float present = presenceOf(piece.piece, push.weight, piece.state.seconds, living);
    if (piece.shown && present > 0.0F && last.x > seenFrom.x && last.y > seenFrom.y &&
        first.x < seenTo.x && first.y < seenTo.y) {
      TurnFrame turn = living ? turnFrame(piece.piece, piece.state.seconds) : TurnFrame{};
      if (!piece.piece.faces.empty()) {
        turn = facingFrame(piece.piece, facings.turns(piece.piece.faces));
        facings.view(piece.piece.faces,
                     holds(seenFrom, seenTo, corner + (piece.piece.size * 0.5F)));
      }
      add(piece, camera, turn, shade, present, living);
      if (living) {
        addJets(piece, camera, jetColour(push), shade);
      }
    }
  }
  insects_.addBehind(quads_, camera, 0.0F);
  quads_.draw(context, pipelines.pieces, push);
}

} // namespace dwe::render
