#pragma once

#include <EventBus.hpp>

#include <cstdint>

namespace dwe::app {

// The game's domain events on the composition's EventBus (composition.md#tick-and-events). Each is
// published where a screen used to raise a flag for another part to take, and reaches its
// subscribers at the end of the same tick phase (or, between the ticks, before the frame's update),
// so the part that used to take the flag reads its own copy at the same moment.

// The partner scenes the story waits on (partner.c: SOME_SCRIPT_SYNC_BIT once one is over).
enum class PartnerSceneKind : std::uint8_t { Death, Curling, Ending };

struct PartnerSceneEnded {
  PartnerSceneKind scene;
};

// The pause menu's questions that leave the game: back to the title, or saved and quit.
enum class GameExit : std::uint8_t { ToTitle, Quit };

struct GameExitChosen {
  GameExit exit;
};

// Publishes on the bus when there is one (a screen built by a test has none).
template <class Event>
void publishOn(modules::EventBus* events, Event event) {
  if (events != nullptr) {
    events->publish(event);
  }
}

} // namespace dwe::app
