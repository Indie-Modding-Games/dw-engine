#include <CommandRouter.hpp>
#include <MenuAction.hpp>
#include <RouteTable.hpp>
#include <RouteTrace.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::routing {
namespace {

// What the UI contract's generator writes: the ids, and their names sorted in the same order.
enum class TestCommand : std::uint16_t { CartAction, OpenMenu, Ping };
constexpr std::array<std::string_view, 3> TestCommandNames{"cart_action", "open_menu", "ping"};

class CartController {
public:
  static constexpr std::string_view Name = "cart";

  static constexpr auto routes() {
    return commands(on<TestCommand::CartAction>(&CartController::act, when<&CartController::open>,
                                                as<MenuActions>),
                    on<TestCommand::Ping>(&CartController::ping),
                    hold<TestCommand::OpenMenu>(when<&CartController::open>));
  }

  void act(MenuAction action) { actions.push_back(action); }
  void ping() { ++pings; }
  [[nodiscard]] bool open() const { return shown; }

  bool shown = false;
  std::vector<MenuAction> actions;
  int pings = 0;
};

class RawController {
public:
  static constexpr std::string_view Name = "raw";

  static constexpr auto routes() { return commands(on<TestCommand::Ping>(&RawController::ping)); }

  void ping(const ui::UiValue& value) { last = value; }

  ui::UiValue last;
};

class ScaleController {
public:
  static constexpr std::string_view Name = "scale";

  static constexpr auto routes() {
    return commands(on<TestCommand::Ping>(&ScaleController::scale, as<ValueOf<double>>));
  }

  void scale(double factor) { factors.push_back(factor); }

  std::vector<double> factors;
};

struct Recorder final : RouteTrace {
  void routed(const ui::UiCommand& command, RouteOutcome outcome) override {
    seen.emplace_back(command.name, outcome);
  }

  std::vector<std::pair<std::string, RouteOutcome>> seen;
};

ui::UiCommand command(std::string name, ui::UiValue value = {}) {
  return {.name = std::move(name), .value = std::move(value)};
}

TEST_CASE("a route runs its handler with the converted argument while its condition holds") {
  CommandRouter router{TestCommandNames};
  CartController cart;
  REQUIRE(router.add(cart));
  CHECK(router.dispatch(command("cart_action", std::string{"up"})) == RouteOutcome::Refused);
  cart.shown = true;
  CHECK(router.dispatch(command("cart_action", std::string{"up"})) == RouteOutcome::Handled);
  CHECK(router.dispatch(command("cart_action", std::string{"sideways"})) == RouteOutcome::Invalid);
  CHECK(router.dispatch(command("cart_action", 2.0)) == RouteOutcome::Invalid);
  CHECK(cart.actions == std::vector{MenuAction::Up});
  CHECK(router.route(command("ping")));
  CHECK(cart.pings == 1);
}

TEST_CASE("a held command is consumed while the screen holds it and passes on otherwise") {
  CommandRouter router{TestCommandNames};
  CartController cart;
  REQUIRE(router.add(cart));
  CHECK(router.dispatch(command("open_menu")) == RouteOutcome::Unrouted);
  CHECK_FALSE(router.route(command("open_menu")));
  cart.shown = true;
  CHECK(router.dispatch(command("open_menu")) == RouteOutcome::Held);
  CHECK(router.handlerOf(1).empty());
}

TEST_CASE("a command outside the contract is unrouted, and a second handler is refused") {
  CommandRouter router{TestCommandNames};
  CartController cart;
  RawController raw;
  REQUIRE(router.add(cart));
  const auto twice = router.add(raw);
  REQUIRE_FALSE(twice.has_value());
  CHECK(twice.error().message == "cart and raw both handle ping: a command has one handler");
  CHECK(router.dispatch(command("pong")) == RouteOutcome::Unrouted);
  CHECK(router.handlerOf(2) == "cart");
}

TEST_CASE("a removed controller's routes and holds are gone, and another may take its commands") {
  CommandRouter router{TestCommandNames};
  CartController cart;
  cart.shown = true;
  REQUIRE(router.add(cart));
  router.remove(CartController::Name);
  CHECK(router.handlerOf(2).empty());
  CHECK(router.dispatch(command("ping")) == RouteOutcome::Unrouted);
  CHECK(router.dispatch(command("open_menu")) == RouteOutcome::Unrouted);
  RawController raw;
  CHECK(router.add(raw).has_value());
  CHECK(router.handlerOf(2) == "raw");
}

TEST_CASE("a handler without a conversion gets the raw value, and every dispatch is traced") {
  CommandRouter router{TestCommandNames};
  RawController raw;
  Recorder trace;
  REQUIRE(router.add(raw));
  router.observe(trace);
  router.route(command("ping", true));
  router.route(command("cart_action"));
  CHECK(raw.last == ui::UiValue{true});
  REQUIRE(trace.seen.size() == 2);
  CHECK(trace.seen[0] == std::pair<std::string, RouteOutcome>{"ping", RouteOutcome::Handled});
  CHECK(trace.seen[1].second == RouteOutcome::Unrouted);
}

TEST_CASE("a value of the handler's kind reaches it as is, and any other kind is invalid") {
  CommandRouter router{TestCommandNames};
  ScaleController scale;
  REQUIRE(router.add(scale));
  CHECK(router.dispatch(command("ping", 1.5)) == RouteOutcome::Handled);
  CHECK(router.dispatch(command("ping", std::string{"1.5"})) == RouteOutcome::Invalid);
  CHECK(router.dispatch(command("ping", true)) == RouteOutcome::Invalid);
  CHECK(scale.factors == std::vector{1.5});
}

TEST_CASE("a row says whether its conditions allow the controller, without running it") {
  CartController cart;
  const auto [act, ping, held] = CartController::routes();
  CHECK_FALSE(act.allows(cart));
  CHECK(ping.allows(cart));
  CHECK_FALSE(held.allows(cart));
  cart.shown = true;
  CHECK(act.allows(cart));
  CHECK(held.allows(cart));
  CHECK(cart.actions.empty());
  CHECK(cart.pings == 0);
}

} // namespace
} // namespace dwe::routing
