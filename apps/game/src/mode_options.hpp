#pragma once

#include <CoreError.hpp>
#include <GameMode.hpp>
#include <UiFrame.hpp>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

inline constexpr std::string_view OptionsVariantSetting = "options.variant";
inline constexpr std::string_view OptionsLockedPrefix = "options.locked.";
inline constexpr std::string_view OptionsHostPrefix = "options.host.";

inline constexpr std::array<std::string_view, 22> FixableOptions{
    "difficulty",          "rare_items",
    "free_exploration",    "extra_toilets",
    "poop_cleanup",        "choose_egg_after_lives_lost",
    "generous_talk",       "quick_battle_start",
    "skip_evolution",      "angemon_event_zone",
    "whamon_in_water",     "shop_job_mode",
    "coop_difficulty",     "boosted_techniques",
    "roaming_rare_chance", "random_eligible_evolution",
    "need_bubble_style",   "card_shop",
    "weather_effects",     "battle_bits",
    "fair_trades",         "island_nature"};

// The options that change the game: a co-op guest plays them as its host does.
inline constexpr std::array<std::string_view, 8> HostedOptions{
    "weather_effects", "card_shop",   "boosted_techniques",  "poop_cleanup",
    "shop_job_mode",   "battle_bits", "roaming_rare_chance", "fair_trades"};

[[nodiscard]] ui::UiValue pinnedUiValue(std::string_view text);
// `settings` with each option at its pin's value; an error when an option does not take it.
[[nodiscard]] core::Result<UserSettings> withPins(const UserSettings& settings,
                                                  std::span<const game::modes::OptionPin> pins);
// `settings` with every pin's value, or as they are when one can't be taken.
[[nodiscard]] UserSettings settingsUnder(const UserSettings& settings,
                                         std::span<const game::modes::OptionPin> pins);
// HostedOptions and the maps' art as this game plays them, from what it published, to send to its
// guests.
[[nodiscard]] std::vector<game::modes::OptionPin> hostedOptions(const ui::UiFrame& ui);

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
  // The co-op host's values, over this mode's: only HostedOptions, each with a value it takes.
  void followHost(std::span<const game::modes::OptionPin> host);
  // The maps' art the story goes by: the host's in co-op, whatever art a guest sees.
  [[nodiscard]] std::optional<std::string> storyMapArt(const UserSettings& settings) const {
    return hostMapArt_ ? hostMapArt_ : settings.ui.mapArt;
  }

private:
  void unpin(std::string_view option);
  void pin(const game::modes::OptionPin& pin);
  void publish(const game::modes::OptionPin& pin);

  std::vector<game::modes::OptionPin> pins_;
  std::optional<std::string> hostMapArt_;
  ui::UiFrame* ui_ = nullptr;
  std::vector<std::pair<std::string, ui::UiValue>> before_;
};

} // namespace dwe::app
