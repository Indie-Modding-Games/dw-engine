#pragma once

#include <CommandId.hpp>
#include <OptionalPort.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

#include "routes/CommandPort.hpp"

namespace dwe::app {

// A controller whose routes hand each of its commands to one port, while the port takes it. The
// port is bound once the part it stands for exists; until then, and without it, the null port
// takes nothing. Named gives the controller's name (Named::Name).
template <class Named, contract::CommandId... Ids>
class ForwardingController {
public:
  static constexpr std::string_view Name = Named::Name;

  static constexpr auto routes() {
    return routing::commands(
        routing::on<Ids>(&ForwardingController::template forward<Ids>,
                         routing::when<&ForwardingController::template takes<Ids>>)...);
  }

  void bind(CommandPort* port) { port_ = modules::OptionalPort<CommandPort>::of(port); }

  template <contract::CommandId Id>
  void forward(const ui::UiValue& value) {
    port_->act(Id, value);
  }
  template <contract::CommandId Id>
  [[nodiscard]] bool takes() const {
    return port_->takes(Id);
  }

private:
  modules::OptionalPort<CommandPort> port_;
};

} // namespace dwe::app
