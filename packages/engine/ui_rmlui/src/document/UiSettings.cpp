#include "document/UiSettings.hpp"

namespace dwe::ui {

void UiSettings::set(std::string_view name, UiValue value, Documents& documents) {
  auto found = values_.find(name);
  if (found != values_.end() && found->second == value) {
    return;
  }
  values_.insert_or_assign(std::string{name}, value);
  documents.forEachVisible([name](Document& document) {
    document.element->callHandler("on_setting", std::string{name});
  });
  auto sourced = eventSources_.find(name);
  if (sourced == eventSources_.end()) {
    return;
  }
  const UiArguments table{{"name", std::string{name}}, {"value", value}};
  for (const UiEventSource& source : sourced->second) {
    if (!source.when || *source.when == value) {
      documents.fireEvent(source.event, table);
    }
  }
}

UiValue UiSettings::value(std::string_view name) const {
  auto found = values_.find(name);
  return found == values_.end() ? UiValue{} : found->second;
}

} // namespace dwe::ui
