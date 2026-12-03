#pragma once

#include <memory>

#include "remote/ControlActions.hpp"
#include "remote/ControlLoads.hpp"

namespace dwe::app {

// The debug control channel (remote_control.hpp) bound to the running game: nothing without the
// control socket the options ask for.
class ControlLink {
public:
  ControlLink(const ControlActions::Deps& actions, const ControlLoads::Deps& loads);

  [[nodiscard]] RemoteControl* control() const { return control_.get(); }
  // The socket's lines in, its gone clients forgotten and the replies out.
  void receive();
  // After the frame's ticks: the requests waiting on them answered.
  void afterFrame(std::uint64_t ticksRun);

private:
  [[nodiscard]] ControlHost host();
  void reply();

  RunTools& tools_;
  ControlActions actions_;
  ControlLoads loads_;
  std::unique_ptr<RemoteControl> control_;
};

} // namespace dwe::app
