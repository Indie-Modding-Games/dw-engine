#pragma once

#include <GameMode.hpp>
#include <UiFrame.hpp>

#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

inline constexpr std::string_view OptionsVariantSetting = "options.variant";
inline constexpr std::string_view OptionsLockedPrefix = "options.locked.";

inline constexpr std::array<std::string_view, 17> FixableOptions{
    "difficulty",          "rare_items",
    "free_exploration",    "extra_toilets",
    "poop_cleanup",        "choose_egg_after_lives_lost",
    "generous_talk",       "quick_battle_start",
    "skip_evolution",      "angemon_event_zone",
    "whamon_in_water",     "shop_job_mode",
    "coop_difficulty",     "boosted_techniques",
    "roaming_rare_chance", "random_eligible_evolution",
    "need_bubble_style"};

[[nodiscard]] ui::UiValue pinnedUiValue(std::string_view text);

class ModeOptions {
public:
  ModeOptions(const game::modes::GameMode* mode, ui::UiFrame* ui);
  ~ModeOptions();
  ModeOptions(const ModeOptions&) = delete;
  ModeOptions& operator=(const ModeOptions&) = delete;
  ModeOptions(ModeOptions&&) = delete;
  ModeOptions& operator=(ModeOptions&&) = delete;

  [[nodiscard]] bool fixes(std::string_view option) const;
  [[nodiscard]] const std::vector<game::modes::OptionPin>& pins() const { return pins_; }

  [[nodiscard]] UserSettings over(const UserSettings& settings) const;

  bool refuse(std::string_view command);

  // `option` takes `own`'s pin instead of this mode's: none when `own` leaves it free.
  void follow(std::string_view option, const game::modes::GameMode* own);

private:
  std::vector<game::modes::OptionPin> pins_;
  ui::UiFrame* ui_ = nullptr;
  std::vector<std::pair<std::string, ui::UiValue>> before_;
};

} // namespace dwe::app
