#pragma once

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

class CoopScreen;

// The co-op room's options: open to join, how far the players roam apart and the co-op difficulty.
class CoopOptions {
public:
  CoopOptions(const OptionContext& context, CoopScreen& lobby) : context_{context}, lobby_{lobby} {}

  void publish();
  bool apply(const ui::UiCommand& command);

private:
  void coopOpenToJoin(const ui::UiValue& value);
  void coopRoam(const ui::UiValue& value);
  void coopDifficulty(const ui::UiValue& value);

  OptionContext context_;
  CoopScreen& lobby_;
};

} // namespace dwe::app
