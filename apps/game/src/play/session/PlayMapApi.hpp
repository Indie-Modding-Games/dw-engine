#pragma once

#include <FingerEvent.hpp>
#include <PlatformEvents.hpp>

#include <glm/vec2.hpp>

#include <span>

#include "play/session/PlayParts.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

// The world map as the frame drives it: the pointer and the fingers on it, its update and its
// picture. Closed, it only gets ready to open.
class PlayWorldMap {
public:
  explicit PlayWorldMap(PlayParts& parts) : parts_(parts) {}

  [[nodiscard]] bool mapOpen() const { return parts_.venues.worldMapScreen.isOpen(); }
  // Before the UI has the event; true when the map's search keeps it.
  bool mapEvent(const platform::Event& event) { return stage().handle(event); }
  void mapTouch(const input::touch::FingerEvent& finger, glm::vec2 window) {
    stage().touch(finger, window);
  }
  // Each frame, before the UI's update.
  void updateMap(const WorldMapMoment& moment) { parts_.venues.worldMapScreen.update(moment); }
  // What is drawn in place of the field.
  [[nodiscard]] std::span<render::Drawer* const> mapDrawers() const {
    return parts_.venues.worldMapScreen.stage().drawers();
  }

private:
  [[nodiscard]] WorldMapStage& stage() { return parts_.venues.worldMapScreen.stage(); }

  PlayParts& parts_;
};

} // namespace dwe::app
