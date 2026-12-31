#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The creatures of the duel's table (card_figures): live when nothing is chosen, or still, as they
// are painted. A duel takes it as it opens.
inline constexpr std::string_view CardFiguresSetting = "card_figures";
inline constexpr std::string_view LiveCardFigures = "live";

[[nodiscard]] std::string_view cardFiguresName(const std::optional<std::string>& saved);

class CardFiguresOptions {
public:
  static constexpr std::string_view Name = "card_figures_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(routing::on<OptionId::CardFigures>(&CardFiguresOptions::change));
  }

  explicit CardFiguresOptions(const OptionContext& context) : context_{context} {}

  void publish();
  void change(const ui::UiValue& value);

private:
  OptionContext context_;
};

} // namespace dwe::app
