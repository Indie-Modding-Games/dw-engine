#pragma once

#include <dwe/ui/ui.hpp>

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "document/Documents.hpp"

namespace dwe::ui {

// The settings the game publishes to the documents, and the events each one fires (the API's
// event_source declarations).
class UiSettings {
public:
  void addSource(const UiEventSource& source) { eventSources_[source.setting].push_back(source); }
  // A changed value tells the shown documents (on_setting) and fires the events it is a source of.
  void set(std::string_view name, UiValue value, Documents& documents);
  [[nodiscard]] UiValue value(std::string_view name) const;

private:
  std::map<std::string, UiValue, std::less<>> values_;
  std::map<std::string, std::vector<UiEventSource>, std::less<>> eventSources_;
};

} // namespace dwe::ui
