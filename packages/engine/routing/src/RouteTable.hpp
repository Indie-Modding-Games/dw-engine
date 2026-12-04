#pragma once

#include <ArgumentConversion.hpp>
#include <RouteCondition.hpp>
#include <RouteOutcome.hpp>
#include <dwe/ui/ui.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace dwe::routing {

enum class RouteKind : std::uint8_t {
  // Runs the controller's handler.
  Handler,
  // Consumes the command while its conditions hold and runs nothing: a talk on screen keeps the
  // pause menu shut. A held command is not handled, so it may still have one handler elsewhere.
  Hold,
};

namespace detail {

template <class Handler>
struct HandlerOf;
template <class C, class... Arguments>
struct HandlerOf<void (C::*)(Arguments...)> {
  using Controller = C;
  static constexpr std::size_t Arity = sizeof...(Arguments);
};

template <class Part>
struct PartTraits {
  template <class Controller>
  static bool allows(const Controller& /*controller*/) {
    return true;
  }
  static constexpr bool Converts = false;
};
template <auto Predicate>
struct PartTraits<WhenPart<Predicate>> {
  template <class Controller>
  static bool allows(const Controller& controller) {
    return WhenPart<Predicate>::allows(controller);
  }
  static constexpr bool Converts = false;
};
template <class Converter>
struct PartTraits<AsPart<Converter>> : PartTraits<void> {
  using Output = typename Converter::Output;
  static constexpr bool Converts = true;
  static auto convert(const ui::UiValue& value) { return Converter::convert(value); }
};

template <class Controller, class... Parts>
bool allowed(const Controller& controller) {
  return (PartTraits<Parts>::allows(controller) && ...);
}

template <class... Parts>
inline constexpr std::size_t ConverterCount =
    (static_cast<std::size_t>(PartTraits<Parts>::Converts) + ... + 0);

template <class First, class... Rest>
struct FirstConverter {
  using Type = std::conditional_t<PartTraits<First>::Converts, PartTraits<First>,
                                  typename FirstConverter<Rest...>::Type>;
};
template <class Last>
struct FirstConverter<Last> {
  using Type = PartTraits<Last>;
};

} // namespace detail

// One row of a controller's route table: the command, the handler and its conditions (when<>) and
// argument conversion (as<>). A handler takes the converted argument, the raw UiValue, or nothing.
template <auto Id, class Handler, class... Parts>
struct Route {
  using Controller = typename detail::HandlerOf<Handler>::Controller;
  static constexpr auto Command = static_cast<std::uint16_t>(std::to_underlying(Id));
  static constexpr RouteKind Kind = RouteKind::Handler;
  static_assert(detail::ConverterCount<Parts...> <= 1, "a route converts its argument once");

  Handler handler;

  // Whether the route's conditions let it run now.
  [[nodiscard]] bool allows(const Controller& controller) const {
    return detail::allowed<Controller, Parts...>(controller);
  }

  RouteOutcome invoke(Controller& controller, const ui::UiValue& value) const {
    if (!allows(controller)) {
      return RouteOutcome::Refused;
    }
    if constexpr (detail::ConverterCount<Parts...> == 1) {
      auto argument = detail::FirstConverter<Parts...>::Type::convert(value);
      if (!argument) {
        return RouteOutcome::Invalid;
      }
      (controller.*handler)(std::move(*argument));
    } else if constexpr (detail::HandlerOf<Handler>::Arity == 1) {
      (controller.*handler)(value);
    } else {
      (controller.*handler)();
    }
    return RouteOutcome::Handled;
  }
};

template <auto Id, class... Parts>
struct HoldRoute {
  static constexpr auto Command = static_cast<std::uint16_t>(std::to_underlying(Id));
  static constexpr RouteKind Kind = RouteKind::Hold;

  template <class Controller>
  [[nodiscard]] bool allows(const Controller& controller) const {
    return detail::allowed<Controller, Parts...>(controller);
  }

  template <class Controller>
  RouteOutcome invoke(const Controller& controller, const ui::UiValue& /*value*/) const {
    return allows(controller) ? RouteOutcome::Held : RouteOutcome::Unrouted;
  }
};

template <auto Id, class Handler, class... Parts>
constexpr Route<Id, Handler, Parts...> on(Handler handler, Parts... /*parts*/) {
  return {handler};
}

template <auto Id, class... Parts>
constexpr HoldRoute<Id, Parts...> hold(Parts... /*parts*/) {
  return {};
}

template <class... Routes>
constexpr std::tuple<Routes...> commands(Routes... routes) {
  return {routes...};
}

// A controller declares its routes in a static constexpr routes() (a complete-class context, so
// the table can name the handlers) and its name for the diagnostics.
template <class C>
concept RouteController = requires {
  { C::Name } -> std::convertible_to<std::string_view>;
  std::tuple_size<decltype(C::routes())>::value;
};

} // namespace dwe::routing
