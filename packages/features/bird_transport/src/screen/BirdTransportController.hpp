#pragma once

#include <CommandId.hpp>
#include <MenuAction.hpp>
#include <RouteTable.hpp>

#include <string_view>

namespace dwe::features::bird_transport {

class BirdTransportPresenter;
class BirdTransportService;

// The bird_transport document's commands while the talk is open: every button comes as
// bird_action, and the game's menu does not open over the carrier.
class BirdTransportController {
public:
  static constexpr std::string_view Name = "bird_transport";

  BirdTransportController(BirdTransportService& service, BirdTransportPresenter& presenter)
      : service_(&service), presenter_(&presenter) {}

  static constexpr auto routes() {
    using contract::CommandId;
    using routing::as;
    using routing::when;
    return routing::commands(
        routing::on<CommandId::BirdAction>(&BirdTransportController::act,
                                           when<&BirdTransportController::talking>,
                                           as<routing::MenuActions>),
        routing::hold<CommandId::OpenMenu>(when<&BirdTransportController::talking>));
  }

  void act(routing::MenuAction action);
  [[nodiscard]] bool talking() const;

private:
  BirdTransportService* service_;
  BirdTransportPresenter* presenter_;
};

} // namespace dwe::features::bird_transport
