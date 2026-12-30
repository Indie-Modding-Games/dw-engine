#include "mode_options.hpp"

#include <CoreLog.hpp>
#include <CoreYaml.hpp>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <variant>

#include "core/settings/StyleOptions.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {

core::Result<UserSettings> withPins(const UserSettings& settings,
                                    std::span<const game::modes::OptionPin> pins) {
  auto text = formatUserSettings(settings);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto tree = core::parseYaml(*text);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  core::YamlNode root = tree->isMapping() ? std::move(*tree) : core::YamlNode::mapping();
  for (const game::modes::OptionPin& pin : pins) {
    root.set(pin.option, core::YamlNode::scalar(pin.value));
  }
  auto emitted = core::emitYaml(root);
  if (!emitted) {
    return std::unexpected{emitted.error()};
  }
  return parseUserSettings(*emitted);
}

ui::UiValue pinnedUiValue(std::string_view text) {
  if (text == "true") {
    return true;
  }
  if (text == "false") {
    return false;
  }
  std::int64_t number = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
  if (error == std::errc{} && end == text.data() + text.size()) {
    return static_cast<double>(number);
  }
  return std::string{text};
}

UserSettings settingsUnder(const UserSettings& settings,
                           std::span<const game::modes::OptionPin> pins) {
  if (pins.empty()) {
    return settings;
  }
  auto pinned = withPins(settings, pins);
  if (!pinned) {
    core::logWarning(messages::ModeOptionsNotApplied, pinned.error().message);
    return settings;
  }
  return std::move(*pinned);
}

std::vector<game::modes::OptionPin> hostedOptions(const ui::UiFrame& ui) {
  std::vector<game::modes::OptionPin> hosted;
  const auto host = [&](std::string_view option) {
    const ui::UiValue value = ui.setting(option);
    if (const bool* on = std::get_if<bool>(&value)) {
      hosted.push_back({.option = std::string{option}, .value = *on ? "true" : "false"});
    } else if (const auto* name = std::get_if<std::string>(&value)) {
      hosted.push_back({.option = std::string{option}, .value = *name});
    }
  };
  std::ranges::for_each(HostedOptions, host);
  host(MapArtSetting);
  return hosted;
}

ModeOptions::ModeOptions(const game::modes::GameMode* mode, ui::UiFrame* ui) : ui_(ui) {
  if (mode != nullptr) {
    for (const game::modes::OptionPin& pin : mode->options) {
      if (!std::ranges::contains(FixableOptions, std::string_view{pin.option})) {
        core::logWarning(messages::ModeOptionRefused, mode->id, pin.option, pin.value,
                         messages::ModeOptionNotFixable);
        continue;
      }
      if (auto checked = withPins({}, std::span{&pin, 1}); !checked) {
        core::logWarning(messages::ModeOptionRefused, mode->id, pin.option, pin.value,
                         checked.error().message);
        continue;
      }
      pins_.push_back(pin);
    }
    if (!pins_.empty()) {
      std::string names;
      for (const game::modes::OptionPin& pin : pins_) {
        names += names.empty() ? pin.option : ", " + pin.option;
      }
      core::logInfo(messages::ModeOptionsFixed, mode->id, names);
    }
  }
  if (ui_ == nullptr) {
    return;
  }
  ui_->setSetting(OptionsVariantSetting, mode != nullptr ? mode->nameKey : std::string{});
  for (const game::modes::OptionPin& pin : pins_) {
    publish(pin);
  }
}

ModeOptions::~ModeOptions() {
  if (ui_ == nullptr) {
    return;
  }
  ui_->setSetting(OptionsVariantSetting, std::string{});
  for (auto& [option, value] : before_) {
    ui_->setSetting(option, std::move(value));
    ui_->setSetting(std::string{OptionsLockedPrefix} + option, false);
    ui_->setSetting(std::string{OptionsHostPrefix} + option, false);
  }
}

bool ModeOptions::fixes(std::string_view option) const {
  return std::ranges::contains(pins_, option, &game::modes::OptionPin::option);
}

UserSettings ModeOptions::over(const UserSettings& settings) const {
  return settingsUnder(settings, pins_);
}

bool ModeOptions::refuse(std::string_view command) {
  const auto pin = std::ranges::find(pins_, command, &game::modes::OptionPin::option);
  if (pin == pins_.end()) {
    return false;
  }
  if (ui_ != nullptr) {
    ui_->setSetting(pin->option, pinnedUiValue(pin->value));
  }
  core::logInfo(messages::ModeOptionLocked, pin->option, pin->value);
  return true;
}

void ModeOptions::follow(std::string_view option, const game::modes::GameMode* own) {
  std::optional<game::modes::OptionPin> next;
  if (own != nullptr) {
    const auto found = std::ranges::find(own->options, option, &game::modes::OptionPin::option);
    if (found != own->options.end()) {
      next = *found;
    }
  }
  const auto current = std::ranges::find(pins_, option, &game::modes::OptionPin::option);
  if (current != pins_.end() && next == *current) {
    return;
  }
  unpin(option);
  if (next && std::ranges::contains(FixableOptions, std::string_view{next->option})) {
    pin(*next);
  }
}

void ModeOptions::followHost(std::span<const game::modes::OptionPin> host) {
  for (const game::modes::OptionPin& option : host) {
    if (option.option == MapArtSetting) {
      hostMapArt_ = option.value;
    }
    if (!std::ranges::contains(HostedOptions, std::string_view{option.option}) ||
        !withPins({}, std::span{&option, 1})) {
      continue;
    }
    unpin(option.option);
    pin(option);
    if (ui_ != nullptr) {
      ui_->setSetting(std::string{OptionsHostPrefix} + option.option, true);
    }
  }
}

void ModeOptions::unpin(std::string_view option) {
  std::erase_if(pins_, [&](const game::modes::OptionPin& pin) { return pin.option == option; });
  const auto saved =
      std::ranges::find(before_, option, &std::pair<std::string, ui::UiValue>::first);
  if (ui_ == nullptr || saved == before_.end()) {
    return;
  }
  ui_->setSetting(saved->first, std::move(saved->second));
  ui_->setSetting(std::string{OptionsLockedPrefix} + saved->first, false);
  before_.erase(saved);
}

void ModeOptions::pin(const game::modes::OptionPin& pin) {
  pins_.push_back(pin);
  publish(pin);
}

void ModeOptions::publish(const game::modes::OptionPin& pin) {
  if (ui_ == nullptr) {
    return;
  }
  before_.emplace_back(pin.option, ui_->setting(pin.option));
  ui_->setSetting(pin.option, pinnedUiValue(pin.value));
  ui_->setSetting(std::string{OptionsLockedPrefix} + pin.option, true);
}

} // namespace dwe::app
