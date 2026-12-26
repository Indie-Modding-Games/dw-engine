#pragma once

#include <FieldInput.hpp>
#include <SceneComponents.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::field {

class Field;

// Another player of a shared game sitting on a figure; without an entity when he does so on a map
// that shares its figures with this one.
struct FigureRider {
  PlayerId id = GuestPlayerId;
  std::int32_t figure = 0;
  std::optional<scene::Entity> entity;
};

// The other players who ride a figure (FigureRide is this game's own), as the shared game tells
// it. Their bodies go with the figure as this game slides it, whatever pose their owners report.
class FigureRiders {
public:
  explicit FigureRiders(Field& field) : field_(&field) {}

  // All of them, in place of the last ones. A figure the map does not have, or nobody can sit on,
  // is left out.
  void set(std::vector<FigureRider> riders);
  void clear() { riders_.clear(); }
  // Puts each body on its seat; every tick, once the figures have moved.
  void carry();

  [[nodiscard]] std::span<const FigureRider> all() const { return riders_; }
  [[nodiscard]] bool taken(std::int32_t figure) const;
  [[nodiscard]] std::optional<std::int32_t> figureUnder(PlayerId id) const;

private:
  Field* field_;
  std::vector<FigureRider> riders_;
};

} // namespace dwe::game::field
