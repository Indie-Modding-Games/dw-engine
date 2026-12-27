#pragma once

#include <MapChange.hpp>

#include <optional>
#include <utility>

namespace dwe::game::field {

class Field;

// Which of the player's map changes may happen: a walked warp, a script warp of a cell and free
// exploration's choice ask it before they fade out or write a trigger. A script's own map change
// (MapTransition::startScriptedMapChange) is its caller's to ask.
class ExitGate {
public:
  explicit ExitGate(const Field& field) : field_(&field) {}

  // An empty filter lets every one through.
  void setFilter(ExitFilter filter) { filter_ = std::move(filter); }
  // Keeps every map change of the player closed, without the filter's notice: a co-op guest goes
  // where the host goes and takes no exit of its own.
  void hold(bool held) { held_ = held; }
  [[nodiscard]] bool held() const { return held_; }
  // The last map change the filter kept closed, once; the player stayed.
  [[nodiscard]] std::optional<MapChange> takeClosed() {
    return std::exchange(closed_, std::nullopt);
  }
  // Whether `change` may happen now; a closed one is remembered for this tick.
  bool open(const MapChange& change);
  // Whether the filter lets the current map's player into another one now.
  [[nodiscard]] bool lets(std::string_view target) const;
  // Whether a map change was kept closed since the last check of the cells.
  [[nodiscard]] bool closedNow() const { return closedNow_; }
  void startCheck() { closedNow_ = false; }

private:
  const Field* field_;
  ExitFilter filter_;
  std::optional<MapChange> closed_;
  bool held_ = false;
  bool closedNow_ = false;
};

} // namespace dwe::game::field
