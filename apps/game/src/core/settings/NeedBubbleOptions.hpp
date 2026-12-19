#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The need bubble's style (need_bubble_style; ui/hud/need_bubble.rcss): classic keeps each skin's
// own bubble, the others draw one look in every skin; balloon_chips when nothing is chosen.
inline constexpr std::string_view NeedBubbleStyleSetting = "need_bubble_style";
inline constexpr std::string_view DefaultNeedBubbleStyle = "balloon_chips";

// The saved choice as the options page shows it: the default for nothing saved or an unknown value.
[[nodiscard]] std::string_view needBubbleStyleName(const std::optional<std::string>& saved);

// The need bubble's options: its style. Only the HUD reads it.
class NeedBubbleOptions {
public:
  static constexpr std::string_view Name = "need_bubble_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(
        routing::on<OptionId::NeedBubbleStyle>(&NeedBubbleOptions::needBubbleStyle));
  }

  explicit NeedBubbleOptions(const OptionContext& context) : context_{context} {}

  void publish();
  // Keeps a known style in the player's settings, saves them and shows the style kept.
  void change(const ui::UiValue& value);

private:
  void needBubbleStyle(const ui::UiValue& value) { change(value); }

  OptionContext context_;
};

} // namespace dwe::app
