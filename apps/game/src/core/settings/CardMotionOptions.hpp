#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// How the cards move on the duel's table (card_motion; ui/card_duel/motion): normal when nothing is
// chosen, fast in half the time, off for a table that shows each change at once. The rules never
// wait for a movement, so the choice stays with each player online.
inline constexpr std::string_view CardMotionSetting = "card_motion";

[[nodiscard]] std::string_view cardMotionName(const std::optional<std::string>& saved);

class CardMotionOptions {
public:
  static constexpr std::string_view Name = "card_motion_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(routing::on<OptionId::CardMotion>(&CardMotionOptions::change));
  }

  explicit CardMotionOptions(const OptionContext& context) : context_{context} {}

  void publish();
  void change(const ui::UiValue& value);

private:
  OptionContext context_;
};

} // namespace dwe::app
