#pragma once

#include <BirdTransportOpening.hpp>

#include <string_view>

namespace dwe::input {
class InputState;
} // namespace dwe::input

namespace dwe::session {
class StoryScenes;
} // namespace dwe::session

namespace dwe::features::bird_transport {

// The document the talk shows (packages/ui_classic/packs/ui_classic/ui/bird_transport).
inline constexpr std::string_view BirdTransportDocument = "bird_transport";

// What the game asks of the bird transport: the story opens it, the frame updates it and the
// engine tick passes the held buttons. The field, the game time and the game's menu wait while it
// is active.
class BirdTransportPort {
public:
  class Null;

  BirdTransportPort() = default;
  BirdTransportPort(const BirdTransportPort&) = delete;
  BirdTransportPort& operator=(const BirdTransportPort&) = delete;
  BirdTransportPort(BirdTransportPort&&) = delete;
  BirdTransportPort& operator=(BirdTransportPort&&) = delete;
  virtual ~BirdTransportPort() = default;

  virtual void open(const BirdTransportOpening& opening) = 0;
  // Once per frame: publishes the talk, and tells the story once it closed.
  virtual void update(session::StoryScenes& scenes) = 0;
  // Once per engine tick.
  virtual void press(const input::InputState& input) = 0;
  [[nodiscard]] virtual bool active() const = 0;
};

// Without the transport the story's routine 10 closes at once: the next update lets a waiting
// story go on where it was.
class BirdTransportPort::Null final : public BirdTransportPort {
public:
  void open(const BirdTransportOpening& opening) override { waiting_ = opening.waits; }
  void update(session::StoryScenes& scenes) override;
  void press(const input::InputState& /*input*/) override {}
  [[nodiscard]] bool active() const override { return false; }

private:
  bool waiting_ = false;
};

} // namespace dwe::features::bird_transport
