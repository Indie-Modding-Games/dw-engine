#pragma once

#include <RouteOutcome.hpp>
#include <RouteTable.hpp>
#include <RouteTrace.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace dwe::routing {

// Gives each UI command to the route its controller declared (D6: the tables are the design). It
// knows the commands by their generated ids (CommandId, from the UI contract) and their names,
// sorted, in the same order. A command has at most one handler; any number of screens may hold it.
class CommandRouter {
public:
  explicit CommandRouter(std::span<const std::string_view> commands);

  // Adds the controller's table; the controller lives as long as the router. Fails when a command
  // gets a second handler or is no command of the contract.
  template <RouteController C>
  core::Result<void> add(C& controller);
  // Takes out every route of the controllers named `owner` (C::Name), before a session-scoped
  // controller goes away.
  void remove(std::string_view owner);
  void observe(RouteTrace& trace);

  RouteOutcome dispatch(const ui::UiCommand& command);
  // Whether a route consumed the command (routing::consumed).
  bool route(const ui::UiCommand& command) { return consumed(dispatch(command)); }

  [[nodiscard]] std::span<const std::string_view> commands() const { return commands_; }
  // The controller whose route handles the command, or empty.
  [[nodiscard]] std::string_view handlerOf(std::size_t command) const;
  // The names of the controllers with a route, each once.
  [[nodiscard]] std::vector<std::string_view> owners() const;

private:
  struct Entry {
    RouteOutcome (*invoke)(void* controller, const ui::UiValue& value) = nullptr;
    void* controller = nullptr;
    std::string_view owner;
  };
  struct Slot {
    std::optional<Entry> handler;
    std::vector<Entry> holds;
  };

  template <class C, std::size_t Index>
  core::Result<void> addRoute(C& controller);
  core::Result<void> addEntry(std::uint16_t command, RouteKind kind, Entry entry);
  [[nodiscard]] std::optional<std::size_t> indexOf(std::string_view name) const;
  [[nodiscard]] static RouteOutcome dispatchTo(const Slot& slot, const ui::UiValue& value);

  std::span<const std::string_view> commands_;
  std::vector<Slot> slots_;
  std::vector<RouteTrace*> traces_;
};

template <RouteController C>
core::Result<void> CommandRouter::add(C& controller) {
  using Table = decltype(C::routes());
  return [&]<std::size_t... Index>(std::index_sequence<Index...>) {
    core::Result<void> added;
    ((added = added ? addRoute<C, Index>(controller) : added), ...);
    return added;
  }(std::make_index_sequence<std::tuple_size_v<Table>>{});
}

template <class C, std::size_t Index>
core::Result<void> CommandRouter::addRoute(C& controller) {
  using Row = std::tuple_element_t<Index, decltype(C::routes())>;
  const Entry entry{.invoke =
                        [](void* to, const ui::UiValue& value) {
                          return std::get<Index>(C::routes()).invoke(*static_cast<C*>(to), value);
                        },
                    .controller = &controller,
                    .owner = C::Name};
  return addEntry(Row::Command, Row::Kind, entry);
}

} // namespace dwe::routing
