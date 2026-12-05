#pragma once

#include <SceneWorld.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::game::field {

class Field;

// The characters (or a character and a wall) standing in each other while the player moves
// freely, and how often that lasted longer than a second.
class OverlapWatch {
public:
  void watch(const Field& field, float seconds);
  void clear() { pairs_.clear(); }
  // How many times two characters (or one and a wall) stood in each other longer than a second
  // while the player moved freely; each such episode is logged once ("[positions] overlap").
  [[nodiscard]] std::int32_t episodes() const { return episodes_; }

private:
  // A pair standing in each other now (a wall is entt::null), for how long.
  struct Pair {
    scene::Entity a{};
    scene::Entity b{};
    std::string names;
    std::int32_t ticks = 0;
    float seconds = 0.0F;
    bool reported = false;
  };

  std::vector<Pair> pairs_;
  std::int32_t episodes_ = 0;
};

} // namespace dwe::game::field
