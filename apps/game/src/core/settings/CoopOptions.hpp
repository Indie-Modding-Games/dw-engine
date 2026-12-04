#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

class CoopScreen;

// The co-op room's options: open to join, how far the players roam apart and the co-op difficulty.
class CoopOptions {
public:
  static constexpr std::string_view Name = "coop_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(routing::on<OptionId::CoopOpenToJoin>(&CoopOptions::coopOpenToJoin),
                             routing::on<OptionId::CoopRoam>(&CoopOptions::coopRoam),
                             routing::on<OptionId::CoopDifficulty>(&CoopOptions::coopDifficulty));
  }

  CoopOptions(const OptionContext& context, CoopScreen& lobby) : context_{context}, lobby_{lobby} {}

  void publish();

private:
  void coopOpenToJoin(const ui::UiValue& value);
  void coopRoam(const ui::UiValue& value);
  void coopDifficulty(const ui::UiValue& value);

  OptionContext context_;
  CoopScreen& lobby_;
};

} // namespace dwe::app
