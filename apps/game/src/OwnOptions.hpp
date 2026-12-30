#pragma once

#include <GameMode.hpp>
#include <UiCommand.hpp>
#include <UiFrame.hpp>

#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The options a mode's new games may start with (GameMode::start): the style group's that no mode
// fixes.
inline constexpr std::array<std::string_view, 4> StartOptions{"map_art", "item_art",
                                                              "weather_effects", "shop_job_mode"};

// The options the playthrough keeps for itself (SessionRuleBook::ownOptions), over the player's:
// the player may change them, and what the mode or a co-op host fixes goes over them (ModeOptions).
class OwnOptions {
public:
  OwnOptions(std::span<const game::modes::OptionPin> own, ui::UiFrame* ui);
  ~OwnOptions();
  OwnOptions(const OwnOptions&) = delete;
  OwnOptions& operator=(const OwnOptions&) = delete;
  OwnOptions(OwnOptions&&) = delete;
  OwnOptions& operator=(OwnOptions&&) = delete;

  [[nodiscard]] const std::vector<game::modes::OptionPin>& pins() const { return pins_; }
  [[nodiscard]] UserSettings over(const UserSettings& settings) const;

  // Whether the change was for one of these; the player's settings keep theirs then.
  bool keep(const ui::UiCommand& command);

private:
  std::vector<game::modes::OptionPin> pins_;
  ui::UiFrame* ui_ = nullptr;
  std::vector<ui::UiValue> before_;
};

} // namespace dwe::app
