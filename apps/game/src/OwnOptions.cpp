#include "OwnOptions.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

#include "mode_options.hpp"

namespace dwe::app {

OwnOptions::OwnOptions(std::span<const game::modes::OptionPin> own, ui::UiFrame* ui) : ui_(ui) {
  std::ranges::copy_if(own, std::back_inserter(pins_), [](const game::modes::OptionPin& pin) {
    return std::ranges::contains(StartOptions, std::string_view{pin.option}) &&
           withPins({}, std::span{&pin, 1}).has_value();
  });
  if (ui_ == nullptr) {
    return;
  }
  for (const game::modes::OptionPin& pin : pins_) {
    before_.push_back(ui_->setting(pin.option));
    ui_->setSetting(pin.option, pinnedUiValue(pin.value));
  }
}

OwnOptions::~OwnOptions() {
  for (std::size_t i = 0; i < before_.size(); ++i) {
    ui_->setSetting(pins_[i].option, std::move(before_[i]));
  }
}

UserSettings OwnOptions::over(const UserSettings& settings) const {
  return settingsUnder(settings, pins_);
}

bool OwnOptions::keep(const ui::UiCommand& command) {
  const auto own = std::ranges::find(pins_, command.name, &game::modes::OptionPin::option);
  if (own == pins_.end()) {
    return false;
  }
  game::modes::OptionPin changed{.option = own->option, .value = ui::valueText(command.value)};
  if (withPins({}, std::span{&changed, 1})) {
    *own = std::move(changed);
  }
  if (ui_ != nullptr) {
    ui_->setSetting(own->option, pinnedUiValue(own->value));
  }
  return true;
}

} // namespace dwe::app
