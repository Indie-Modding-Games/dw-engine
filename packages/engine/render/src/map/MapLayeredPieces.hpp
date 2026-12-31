#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapFacings.hpp>
#include <MapLayerImages.hpp>
#include <MapLayerInstances.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLayers.hpp>
#include <MapStander.hpp>
#include <MapSwitches.hpp>
#include <RenderDrawer.hpp>

#include <map/MapHaze.hpp>
#include <map/MapLayeredInsects.hpp>
#include <map/MapLayeredMotion.hpp>
#include <map/MapLayeredPipelines.hpp>
#include <map/MapLayeredPoints.hpp>
#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>
#include <map/MapPieceState.hpp>
#include <map/PieceOpenings.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::render {

// The pieces of a map in layers and its insects, drawn far to near behind whatever is nearer.
class MapLayeredPieces {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures,
            const MapCamera& camera);
  void release() {
    pieces_.clear();
    openings_.clear();
    insects_.release();
  }
  // Shows the pieces the story and the map's objects say, moved as the sprite they stand for.
  void follow(const MapLayerInstances& objects, const MapSwitches& switches);
  // Moves on; `player` is a background pixel.
  void update(double seconds, glm::vec2 player, const MapSwitches& switches);
  // Lets the characters behind them be seen.
  void open(double seconds, const MapStanders& standers, const MapCamera& camera) {
    openings_.update(seconds, standers, camera);
  }
  // Tells which of them face where the story says.
  void nameFacings(MapFacings& facings) const;
  // At rest, or where the last update left them, in the haze there is.
  void draw(DrawContext& context, const MapCamera& camera, const MapLayeredPipelines& pipelines,
            const LayeredPush& push, MapFacings& facings, float shade, bool living,
            const std::optional<HazeShown>& haze);

private:
  struct Piece {
    assets::MapPiece piece;
    float depth = 0.0F;
    // How far from its place at rest it may be drawn.
    float reach = 0.0F;
    glm::uvec4 pictures{0};
    // From background pixels to the sheet's uv: scaled, then moved.
    glm::vec2 uvScale{0.0F};
    glm::vec2 uvFrom{0.0F};
    bool shown = true;
    // How far its sprite has moved.
    glm::vec2 carried{0.0F};
    // Where its part of that sprite has gone, once the story broke it up; and whether it lies on
    // the floor.
    MapLayerPart gone{};
    bool lying = false;
    MapPieceState state{};
    // Its place in the openings, of one that may open.
    std::optional<std::size_t> opening{};
  };

  // Lets those that may open do so.
  void loadOpenings(const assets::MapLayerImages& images);
  // Puts them from far to near again when one that stands on the ground was moved.
  void sort(const MapCamera& camera);
  void add(const Piece& piece, const MapCamera& camera, const TurnFrame& turn, float shade,
           float present, bool living);
  // Adds the piece showing one frame of its sheet.
  void addFrame(const Piece& piece, const MapCamera& camera, bool living, std::int32_t frame,
                glm::vec2 tint);

  // Adds the water of its jets.
  void addJets(const Piece& piece, const MapCamera& camera, const glm::vec3& colour, float shade);

  std::vector<Piece> pieces_;
  PieceOpenings openings_;
  MapLayeredInsects insects_;
  // Just loaded: what the story has stopped is still from the start.
  bool fresh_ = true;
  bool moved_ = false;
  glm::vec2 mapSize_{1.0F};
  MapLayeredQuads quads_;
  std::optional<HazeShown> haze_;
  std::vector<LayeredPoint> water_;
};

} // namespace dwe::render
