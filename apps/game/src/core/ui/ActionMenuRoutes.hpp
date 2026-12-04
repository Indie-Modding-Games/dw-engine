#pragma once

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <RouteTable.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/ui.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace dwe::app {

// The routes of a menu whose document sends every button as one command's text (up, confirm,
// extra...): the text goes to Menu::act while Menu::active() holds, and the game's menu does not
// open over it meanwhile. Menu derives from it (ActionMenuRoutes<Menu, CommandId::X>) and lives
// as long as the router it adds its routes to.
template <class Menu, contract::CommandId Action>
class ActionMenuRoutes {
public:
  static constexpr std::string_view Name = contract::commandName(Action);

  static constexpr auto routes() {
    constexpr auto whileOpen = routing::when<&ActionMenuRoutes::open>;
    return routing::commands(routing::on<Action>(&ActionMenuRoutes::onAction, whileOpen),
                             routing::hold<contract::CommandId::OpenMenu>(whileOpen));
  }

  core::Result<void> addRoutes(routing::CommandRouter& router) { return router.add(*this); }

  [[nodiscard]] bool open() const { return static_cast<const Menu&>(*this).active(); }

  void onAction(const ui::UiValue& value) {
    if (const auto* action = std::get_if<std::string>(&value)) {
      static_cast<Menu&>(*this).act(*action);
    }
  }
};

} // namespace dwe::app
