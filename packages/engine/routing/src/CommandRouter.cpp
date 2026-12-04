#include <CommandRouter.hpp>
#include <dwe/core/message.hpp>

#include <algorithm>

namespace dwe::routing {
namespace {

constexpr std::string_view UnknownCommand = "{} routes command number {}, which the contract lacks";
constexpr std::string_view SecondHandler = "{} and {} both handle {}: a command has one handler";

} // namespace

CommandRouter::CommandRouter(std::span<const std::string_view> commands)
    : commands_(commands), slots_(commands.size()) {}

void CommandRouter::observe(RouteTrace& trace) {
  traces_.push_back(&trace);
}

RouteOutcome CommandRouter::dispatch(const ui::UiCommand& command) {
  const std::optional<std::size_t> index = indexOf(command.name);
  const RouteOutcome outcome =
      index ? dispatchTo(slots_[*index], command.value) : RouteOutcome::Unrouted;
  for (RouteTrace* trace : traces_) {
    trace->routed(command, outcome);
  }
  return outcome;
}

void CommandRouter::remove(std::string_view owner) {
  for (Slot& slot : slots_) {
    if (slot.handler && slot.handler->owner == owner) {
      slot.handler.reset();
    }
    std::erase_if(slot.holds, [owner](const Entry& entry) { return entry.owner == owner; });
  }
}

std::vector<std::string_view> CommandRouter::owners() const {
  std::vector<std::string_view> names;
  for (const Slot& slot : slots_) {
    if (slot.handler) {
      names.push_back(slot.handler->owner);
    }
    for (const Entry& hold : slot.holds) {
      names.push_back(hold.owner);
    }
  }
  std::ranges::sort(names);
  const auto repeated = std::ranges::unique(names);
  names.erase(repeated.begin(), repeated.end());
  return names;
}

std::string_view CommandRouter::handlerOf(std::size_t command) const {
  if (command >= slots_.size() || !slots_[command].handler) {
    return {};
  }
  return slots_[command].handler->owner;
}

core::Result<void> CommandRouter::addEntry(std::uint16_t command, RouteKind kind, Entry entry) {
  if (command >= slots_.size()) {
    return core::fail(core::formatMessage(UnknownCommand, entry.owner, command));
  }
  Slot& slot = slots_[command];
  if (kind == RouteKind::Hold) {
    slot.holds.push_back(entry);
    return {};
  }
  if (slot.handler) {
    return core::fail(
        core::formatMessage(SecondHandler, slot.handler->owner, entry.owner, commands_[command]));
  }
  slot.handler = entry;
  return {};
}

std::optional<std::size_t> CommandRouter::indexOf(std::string_view name) const {
  const auto found = std::ranges::lower_bound(commands_, name);
  if (found == commands_.end() || *found != name) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - commands_.begin());
}

RouteOutcome CommandRouter::dispatchTo(const Slot& slot, const ui::UiValue& value) {
  for (const Entry& hold : slot.holds) {
    if (hold.invoke(hold.controller, value) == RouteOutcome::Held) {
      return RouteOutcome::Held;
    }
  }
  if (!slot.handler) {
    return RouteOutcome::Unrouted;
  }
  return slot.handler->invoke(slot.handler->controller, value);
}

} // namespace dwe::routing
