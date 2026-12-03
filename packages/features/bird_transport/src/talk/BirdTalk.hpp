#pragma once

#include <BirdTransportOpening.hpp>
#include <dwe/game/story/section_host.hpp>

#include <cstdint>
#include <optional>

#include "talk/BirdCursor.hpp"
#include "talk/BirdTransportPhase.hpp"

namespace dwe::features::bird_transport {

// Where the talk with the carrier is, as the presenter shows it.
struct BirdTalk {
  BirdTransportOpening opening;
  BirdTransportPhase phase = BirdTransportPhase::Closed;
  BirdCursor cursor;
  // DIALOGUE_SELECTION.current: 0 yes, 1 no.
  std::int32_t choice = 0;
};

// Whether the story waits for the talk to close, and the MAPHEAD section it goes on at.
class BirdStoryWait {
public:
  using Jump = std::optional<game::story::SectionRef>;

  void open(bool waits) {
    waiting_ = waits;
    travelSection_.reset();
  }
  void close(std::optional<std::int32_t> travelSection) { travelSection_ = travelSection; }

  // Where the story goes on, once.
  [[nodiscard]] std::optional<Jump> take() {
    if (!waiting_) {
      return std::nullopt;
    }
    waiting_ = false;
    Jump jump;
    if (travelSection_) {
      jump = game::story::SectionRef{.script = 0,
                                     .section = static_cast<std::uint16_t>(*travelSection_)};
    }
    travelSection_.reset();
    return jump;
  }

private:
  bool waiting_ = false;
  std::optional<std::int32_t> travelSection_;
};

} // namespace dwe::features::bird_transport
