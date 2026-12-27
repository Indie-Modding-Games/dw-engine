#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayers.hpp>
#include <MapStander.hpp>

#include <map/PieceCover.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace dwe::render {

// How far from the middle of a character, in background pixels, what opens round it is whole again.
inline constexpr float ClearRadius = 85.0F;

// Whether a piece may open: scenery that is always there. What the story moves stays as it is, and
// so do a light and what is animated, which one sees through.
[[nodiscard]] bool mayOpen(const assets::MapPiece& piece);

// The pieces in front of the player and the partner, which let them be seen. They open together,
// once one of them is over a head: what only covers the feet hides nobody.
class PieceOpenings {
public:
  void clear();
  // Adds a piece that may open, at a view depth; the pieces count from 0.
  void add(PieceCover cover, float depth);
  // Opens and closes them; the first time they already are as they should.
  void update(double seconds, const MapStanders& standers, const MapCamera& camera);
  // Whether some of the piece is less than whole.
  [[nodiscard]] bool opened(std::size_t piece) const;
  // How much of it is left at a background pixel, 0 to 1.
  [[nodiscard]] float leftAt(std::size_t piece, glm::vec2 pixel) const;

private:
  struct Front {
    PieceCover cover;
    float depth = 0.0F;
    std::array<float, MaxMapStanders> open{};
  };
  struct Figure {
    PixelRect head;
    glm::vec2 middle{0.0F};
    float radius = ClearRadius;
    float depth = 0.0F;
    // How much of a piece is left over its middle.
    float least = 1.0F;
    bool hidden = false;
  };

  [[nodiscard]] static std::optional<Figure> figureOf(const MapStander& stander,
                                                      const MapCamera& camera);
  // Whether enough of its head is behind the pieces.
  [[nodiscard]] bool hides(const Figure& figure) const;

  std::vector<Front> fronts_;
  std::array<Figure, MaxMapStanders> figures_{};
  bool fresh_ = true;
};

} // namespace dwe::render
