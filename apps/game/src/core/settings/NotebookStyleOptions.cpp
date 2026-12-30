#include "core/settings/NotebookStyleOptions.hpp"

#include <algorithm>
#include <array>

namespace dwe::app {

std::string_view notebookStyleName(const std::optional<std::string>& saved) {
  constexpr std::array<std::string_view, 3> Names{"book", "board", "map"};
  const auto found = std::ranges::find(Names, saved.value_or(""));
  return found != Names.end() ? *found : Names.front();
}

void NotebookStyleOptions::publish() {
  context_.ui.setSetting(NotebookStyleSetting,
                         std::string{notebookStyleName(context_.config.settings.ui.notebookStyle)});
}

void NotebookStyleOptions::change(const ui::UiValue& value) {
  if (const std::string* name = textOf(value);
      name != nullptr && notebookStyleName(*name) == *name) {
    context_.config.settings.ui.notebookStyle = *name;
  }
  publish();
  context_.keep([](PlaySession&) {});
}

} // namespace dwe::app
