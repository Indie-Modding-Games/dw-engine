#pragma once

#include <CoreMath.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace dwe::game::field {

// Where the moved figures of every map stand (assets::figureKeyOf), in the original's x and z: what
// a save keeps. A map that shares another's figures has no places of its own
// (assets::figuresMapOf). A figure at home has no entry. It says nothing of whether the map or the
// figure still exists, so a pack taken off and put back finds its figures where they were.
class FigureStore {
public:
  using Places = std::map<std::int32_t, glm::ivec2>;

  void put(std::string_view map, std::int32_t figure, glm::ivec2 point);
  void forget(std::string_view map, std::int32_t figure);
  void forget(std::string_view map);
  void clear() { maps_.clear(); }
  [[nodiscard]] const Places& of(std::string_view map) const;
  [[nodiscard]] const std::map<std::string, Places, std::less<>>& maps() const { return maps_; }

private:
  std::map<std::string, Places, std::less<>> maps_;
};

} // namespace dwe::game::field
