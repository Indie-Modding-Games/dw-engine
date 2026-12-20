#pragma once

#include <ScriptVm.hpp>
#include <UiValue.hpp>
#include <VirtualFileSystem.hpp>

#include <span>
#include <string>
#include <vector>

namespace dwe::ui {

// The UI API's Lua (ApiFolder): the namespaces it makes and the event sources it declares.
class UiApiScripts {
public:
  // Runs the API's Lua with the globals, in the order of the files' names. A file from outside the
  // engine's layers does not run; an error is logged and the next file runs. While they run, and
  // only then, the global event_source(setting, event[, value]) declares that a change of the
  // setting (to that value, when one is given) fires the event (UiEventSource): the API's events
  // over the settings the game publishes.
  void load(script::ScriptVm& vm, const assets::VirtualFileSystem& files);

  // The event sources the API's Lua declared.
  [[nodiscard]] std::span<const UiEventSource> eventSources() const { return eventSources_; }
  // The global tables the API's Lua made: its namespaces.
  [[nodiscard]] std::span<const std::string> namespaces() const { return namespaces_; }

private:
  void runScripts(script::ScriptVm& vm, const assets::VirtualFileSystem& files);

  std::vector<UiEventSource> eventSources_;
  std::vector<std::string> namespaces_;
};

} // namespace dwe::ui
