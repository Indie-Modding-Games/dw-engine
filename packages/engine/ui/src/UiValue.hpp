#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace dwe::ui {

// A value passed between the menus and the app: nothing, a switch, a number or a text.
using UiValue = std::variant<std::monostate, bool, double, std::string>;

// A value as text, for logs and checks: true or false, the number, the text, or `none` for nothing.
[[nodiscard]] std::string valueText(const UiValue& value, std::string_view none = "-");

// What a document is shown with (ui.show's third argument): its on_show handler gets them as a
// table, so one menu can tell the next where to start without a setting in between.
using UiArguments = std::map<std::string, UiValue, std::less<>>;

// The `version` of every event's table.
inline constexpr double UiEventVersion = 1.0;

// A setting whose changes the UI tells the documents as an event of the UI API (hooks.on in their
// scripts): the event's table is {version = 1, name = the setting, value = its new value}. The
// API's Lua declares them (ui/api/*.lua: event_source). With a value, only a change to that value
// fires it: battle.active turning true starts a battle, turning false ends it.
struct UiEventSource {
  std::string setting;
  std::string event;
  std::optional<UiValue> when{};
};

} // namespace dwe::ui
