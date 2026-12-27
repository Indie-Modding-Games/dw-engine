#include "core/settings/CardMotionOptions.hpp"

#include <algorithm>
#include <array>

namespace dwe::app {

std::string_view cardMotionName(const std::optional<std::string>& saved) {
  constexpr std::array<std::string_view, 3> Names{"normal", "fast", "off"};
  const auto* const found = std::ranges::find(Names, saved.value_or(""));
  return found != Names.end() ? *found : Names.front();
}

void CardMotionOptions::publish() {
  context_.ui.setSetting(CardMotionSetting,
                         std::string{cardMotionName(context_.config.settings.ui.cardMotion)});
}

void CardMotionOptions::change(const ui::UiValue& value) {
  if (const std::string* name = textOf(value); name != nullptr && cardMotionName(*name) == *name) {
    context_.config.settings.ui.cardMotion = *name;
  }
  publish();
  context_.keep([](PlaySession&) {});
}

} // namespace dwe::app
