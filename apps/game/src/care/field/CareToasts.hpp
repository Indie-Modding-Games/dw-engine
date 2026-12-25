#pragma once

#include <UiFrame.hpp>

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::app {

// Whether a notice is up.
inline constexpr std::string_view CareToastShownSetting = "poop_care.toast.shown";

// One line of the care HUD's notices: a text key and what it names.
struct CareToast {
  std::string key{};
  std::string name{};
  std::string thing{};
  std::int32_t number = 0;
};

// The care HUD's notices, one at a time for ToastSeconds each.
class CareToasts {
public:
  explicit CareToasts(ui::UiFrame& ui) : ui_(&ui) {}

  void push(CareToast toast) { toasts_.push_back(std::move(toast)); }
  // Counts the shown notice down; the next one comes up once it runs out.
  void tick(double seconds);
  // The first notice to the HUD, when none is counting down.
  void publish();
  // While a screen covers the field the notice hides with its time stopped, and comes back after
  // it.
  void setCovered(bool covered);

private:
  ui::UiFrame* ui_;
  std::deque<CareToast> toasts_;
  double seconds_ = 0.0;
  bool covered_ = false;
  std::int32_t revision_ = 0;
};

} // namespace dwe::app
