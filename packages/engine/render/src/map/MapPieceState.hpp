#pragma once

#include <CoreMath.hpp>
#include <MapLayers.hpp>

namespace dwe::render {

// From 0 to 1 and back at an even pace, taking `took` seconds.
float eased(float now, bool wanted, double seconds, float took);

// What the story and the player have done to a piece.
struct MapPieceState {
  // How long it has moved, and how much of its pace it has: a wheel that stops stays as it is.
  double seconds = 0.0;
  float pace = 1.0F;
  // How far a shy piece has gone, 0 to 1, and which way.
  float gone = 0.0F;
  glm::vec2 away{0.0F, -1.0F};

  void update(const assets::MapPiece& piece, double passed, glm::vec2 player, bool on);
  // How far it is from where its move would have it, in background pixels.
  [[nodiscard]] glm::vec2 moved(const assets::MapPiece& piece) const;
};

} // namespace dwe::render
