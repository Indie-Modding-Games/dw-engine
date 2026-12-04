#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

namespace dwe::app {

class ShopFlow;

// The shop_menu document's commands while a visit is open; the game's menu does not open over the
// shop.
class ShopController {
public:
  static constexpr std::string_view Name = "shop";

  explicit ShopController(ShopFlow& flow) : flow_(&flow) {}

  static constexpr auto routes() {
    using contract::CommandId;
    using routing::on;
    using routing::when;
    constexpr auto whileOpen = when<&ShopController::open>;
    return routing::commands(on<CommandId::ShopNext>(&ShopController::next, whileOpen),
                             on<CommandId::ShopChoice>(&ShopController::choose, whileOpen),
                             on<CommandId::ShopCursor>(&ShopController::cursor, whileOpen),
                             on<CommandId::ShopPick>(&ShopController::pick, whileOpen),
                             on<CommandId::ShopAmount>(&ShopController::amount, whileOpen),
                             on<CommandId::ShopAmountMax>(&ShopController::most, whileOpen),
                             on<CommandId::ShopConfirm>(&ShopController::confirm, whileOpen),
                             on<CommandId::ShopBack>(&ShopController::back, whileOpen),
                             routing::hold<CommandId::OpenMenu>(whileOpen));
  }

  [[nodiscard]] bool open() const;
  void next();
  void choose(const ui::UiValue& value);
  void cursor(const ui::UiValue& value);
  void pick(const ui::UiValue& value);
  void amount(const ui::UiValue& value);
  void most();
  void confirm();
  void back();

private:
  ShopFlow* flow_;
};

} // namespace dwe::app
