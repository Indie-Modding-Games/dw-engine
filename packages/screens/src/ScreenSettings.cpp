#include <ScreenSettings.hpp>

#include <format>
#include <variant>

namespace dwe::screens {

std::string listEntryName(std::string_view list, std::size_t index, std::string_view field) {
  return std::format("{}.{}.{}", list, index, field);
}

std::string listCountName(std::string_view list) {
  return std::format("{}.count", list);
}

void publish(ui::UiFrame& ui, const ScreenSettings& settings, std::string_view revision) {
  bool changed = false;
  for (const ScreenSetting& setting : settings) {
    if (ui.setting(setting.name) != setting.value) {
      ui.setSetting(setting.name, setting.value);
      changed = true;
    }
  }
  if (changed) {
    countUp(ui, revision);
  }
}

void countUp(ui::UiFrame& ui, std::string_view revision) {
  const ui::UiValue current = ui.setting(revision);
  const double* count = std::get_if<double>(&current);
  ui.setSetting(revision, (count == nullptr ? 0.0 : *count) + 1.0);
}

} // namespace dwe::screens
