#pragma once

#include <BirdTransportOpening.hpp>
#include <MenuAction.hpp>
#include <dwe/game/story/story_ports.hpp>

#include <cstdint>
#include <optional>

#include "talk/BirdTalk.hpp"

namespace dwe::input {
class InputState;
} // namespace dwe::input

namespace dwe::session {
class BirdTransport;
class StoryLock;
} // namespace dwe::session

namespace dwe::features::bird_transport {

struct BirdTransportServiceDeps {
  session::BirdTransport& transport;
  game::story::SoundPort& sound;
  const session::StoryLock& lock;
};

// The talk with the carrier: the greeting, the list of places, the confirmation and the yes or
// no; a yes ends it with the travel section the story goes on at.
class BirdTransportService {
public:
  using Jump = BirdStoryWait::Jump;

  explicit BirdTransportService(BirdTransportServiceDeps deps) : deps_(deps) {}

  // False when the transport does not open (no rules, money or story): the talk stays closed.
  bool open(const BirdTransportOpening& opening);
  void act(routing::MenuAction action);
  void press(const input::InputState& input);
  // Once the talk closed and the story waits for it: where the story goes on, once.
  [[nodiscard]] std::optional<Jump> takeClosed();

  [[nodiscard]] bool active() const { return talk_.phase != BirdTransportPhase::Closed; }
  [[nodiscard]] const BirdTalk& talk() const { return talk_; }
  [[nodiscard]] const session::BirdTransport& transport() const { return deps_.transport; }

private:
  void actInList(routing::MenuAction action);
  void actInChoice(routing::MenuAction action);
  void refuse();
  void close(std::optional<std::int32_t> travelSection);

  BirdTransportServiceDeps deps_;
  BirdTalk talk_;
  BirdStoryWait wait_;
};

} // namespace dwe::features::bird_transport
