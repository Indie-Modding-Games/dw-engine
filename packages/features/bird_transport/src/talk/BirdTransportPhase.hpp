#pragma once

#include <cstdint>
#include <string_view>

namespace dwe::features::bird_transport {

// The talk's steps (tickBirdraTransport's states), for the document, the tests and the log.
enum class BirdTransportPhase : std::uint8_t {
  Closed,
  Greeting, // state 0: line 4
  List,     // state 3: the money box and the menu, line 4 under them
  Confirm,  // tickBirdraTransportMenu's confirm: line 6
  Choice,   // state 4: the yes-or-no
  Farewell, // state 6: line 5, the boxes closed
};

[[nodiscard]] constexpr std::string_view phaseName(BirdTransportPhase phase) {
  switch (phase) {
  case BirdTransportPhase::Closed:
    return "closed";
  case BirdTransportPhase::Greeting:
    return "greeting";
  case BirdTransportPhase::List:
    return "list";
  case BirdTransportPhase::Confirm:
    return "confirm";
  case BirdTransportPhase::Choice:
    return "choice";
  case BirdTransportPhase::Farewell:
    return "farewell";
  }
  return "?";
}

} // namespace dwe::features::bird_transport
